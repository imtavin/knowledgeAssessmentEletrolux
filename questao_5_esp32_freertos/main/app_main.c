#include "uart_protocol.h"

#include <inttypes.h>
#include <string.h>

#include "driver/uart.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#define ACK_STATUS_OK 0U
#define ACK_STATUS_INVALID_PAYLOAD 1U
#define ACK_STATUS_UNKNOWN_COMMAND 2U

/* A ISR pertence ao driver; esta camada trata eventos em contexto de task. */
static const char *TAG = "question_5";
static const uart_port_t UART_PORT = (uart_port_t)CONFIG_Q5_UART_PORT;
static QueueHandle_t uart_event_queue;

static uint32_t monotonic_ms(void)
{
    return (uint32_t)((uint64_t)esp_timer_get_time() / 1000ULL);
}

static bool duration_elapsed(
    uint32_t now_ms, uint32_t since_ms, uint32_t duration_ms)
{
    /* Subtração modular mantém o timeout correto após o wraparound. */
    return (uint32_t)(now_ms - since_ms) >= duration_ms;
}

static bool send_frame(const uart_frame_t *frame)
{
    /* Buffer fixo mantém o caminho de transmissão sem alocação dinâmica. */
    uint8_t encoded[UART_PROTOCOL_MAX_FRAME_SIZE];
    size_t encoded_length = 0U;

    if (!uart_protocol_encode(frame, encoded, sizeof(encoded), &encoded_length)) {
        return false;
    }

    const int written = uart_write_bytes(UART_PORT, encoded, encoded_length);
    if ((written < 0) || ((size_t)written != encoded_length)) {
        return false;
    }

    /* Aguarda o fim físico antes de o driver desabilitar o DE do RS-485. */
    return uart_wait_tx_done(UART_PORT, pdMS_TO_TICKS(100U)) == ESP_OK;
}

static void send_ack(const uart_frame_t *received, uint8_t status)
{
    /* O mesmo número de sequência relaciona a resposta ao comando recebido. */
    uart_frame_t ack = {
        .version = UART_PROTOCOL_VERSION,
        .destination = received->source,
        .source = (uint8_t)CONFIG_Q5_LOCAL_ADDRESS,
        .sequence = received->sequence,
        .command = UART_COMMAND_ACK,
        .payload_length = 1U,
        .payload = {status},
    };

    if (!send_frame(&ack)) {
        ESP_LOGE(TAG, "Falha ao transmitir ACK da sequencia %u",
                 (unsigned int)received->sequence);
    }
}

static void handle_valid_frame(const uart_frame_t *frame)
{
    if (!uart_protocol_is_for_device(
            frame, (uint8_t)CONFIG_Q5_LOCAL_ADDRESS)) {
        return;
    }

    if (frame->command == UART_COMMAND_SET_SIGNED_VALUE) {
        size_t offset = 0U;
        int32_t value = 0;
        const bool payload_ok = (frame->payload_length == 4U) &&
            uart_payload_read_i32_le(
                frame->payload, frame->payload_length, &offset, &value);

        if (payload_ok) {
            ESP_LOGI(TAG, "Valor recebido: %" PRId32, value);
        } else {
            ESP_LOGW(TAG, "Payload invalido para SET_SIGNED_VALUE");
        }

        /* Broadcast não recebe ACK para evitar colisão entre vários nós. */
        if (frame->destination != UART_PROTOCOL_BROADCAST_ADDRESS) {
            send_ack(frame, payload_ok ? ACK_STATUS_OK : ACK_STATUS_INVALID_PAYLOAD);
        }
        return;
    }

    if (frame->command == UART_COMMAND_ACK) {
        if (frame->payload_length == 1U) {
            ESP_LOGI(TAG, "ACK recebido: sequencia %u, status %u",
                     (unsigned int)frame->sequence,
                     (unsigned int)frame->payload[0]);
        } else {
            ESP_LOGW(TAG, "ACK descartado: payload invalido");
        }
        return;
    }

    ESP_LOGW(TAG, "Comando desconhecido: 0x%04x",
             (unsigned int)frame->command);
    if (frame->destination != UART_PROTOCOL_BROADCAST_ADDRESS) {
        send_ack(frame, ACK_STATUS_UNKNOWN_COMMAND);
    }
}

static void consume_uart_data(uart_parser_t *parser, size_t event_size)
{
    uint8_t bytes[128];
    size_t remaining = event_size;

    while (remaining > 0U) {
        const size_t requested = remaining < sizeof(bytes) ? remaining : sizeof(bytes);
        const int received = uart_read_bytes(
            UART_PORT, bytes, requested, pdMS_TO_TICKS(20U));
        if (received <= 0) {
            ESP_LOGW(TAG, "Evento RX sem todos os bytes esperados");
            break;
        }
        remaining -= (size_t)received;

        for (int index = 0; index < received; ++index) {
            uart_frame_t frame;
            const uart_parse_result_t result = uart_parser_consume(
                parser, bytes[index], &frame);

            switch (result) {
            case UART_PARSE_FRAME_READY:
                handle_valid_frame(&frame);
                break;
            case UART_PARSE_CRC_ERROR:
                ESP_LOGW(TAG, "Frame descartado: CRC invalido");
                break;
            case UART_PARSE_LENGTH_ERROR:
                ESP_LOGW(TAG, "Frame descartado: tamanho invalido");
                break;
            case UART_PARSE_VERSION_ERROR:
                ESP_LOGW(TAG, "Frame descartado: versao invalida");
                break;
            case UART_PARSE_IN_PROGRESS:
                break;
            default:
                ESP_LOGE(TAG, "Erro interno do parser");
                uart_parser_init(parser);
                break;
            }
        }
    }
}

static void uart_event_task(void *context)
{
    (void)context;
    uart_parser_t parser;
    const TickType_t configured_wait = pdMS_TO_TICKS(CONFIG_Q5_FRAME_TIMEOUT_MS);
    const TickType_t queue_wait = configured_wait > 0U ? configured_wait : 1U;
    uint32_t last_data_ms = monotonic_ms();
    uart_parser_init(&parser);

    for (;;) {
        uart_event_t event;
        const BaseType_t has_event = xQueueReceive(
            uart_event_queue, &event, queue_wait);
        const uint32_t now_ms = monotonic_ms();

        /* Um frame parcial não pode bloquear a sincronização indefinidamente. */
        if ((parser.state != UART_PARSER_WAIT_SOF_1) &&
            duration_elapsed(
                now_ms, last_data_ms, (uint32_t)CONFIG_Q5_FRAME_TIMEOUT_MS)) {
            ESP_LOGW(TAG, "Frame parcial descartado por timeout");
            uart_parser_init(&parser);
        }

        if (has_event != pdTRUE) {
            continue;
        }

        /* A ISR do driver só sinaliza; parsing e logs ficam nesta task. */
        switch (event.type) {
        case UART_DATA:
            consume_uart_data(&parser, event.size);
            last_data_ms = now_ms;
            break;
        case UART_FIFO_OVF:
        case UART_BUFFER_FULL:
            ESP_LOGE(TAG, "Overflow de recepcao; stream reiniciado");
            ESP_ERROR_CHECK(uart_flush_input(UART_PORT));
            xQueueReset(uart_event_queue);
            uart_parser_init(&parser);
            break;
        case UART_PARITY_ERR:
            ESP_LOGW(TAG, "Erro de paridade");
            uart_parser_init(&parser);
            break;
        case UART_FRAME_ERR:
            ESP_LOGW(TAG, "Erro de framing");
            uart_parser_init(&parser);
            break;
        default:
            break;
        }
    }
}

static esp_err_t configure_uart(void)
{
    const uart_config_t config = {
        .baud_rate = CONFIG_Q5_UART_BAUD_RATE,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .rx_flow_ctrl_thresh = 0U,
        .source_clk = UART_SCLK_DEFAULT,
    };

    ESP_RETURN_ON_ERROR(uart_param_config(UART_PORT, &config), TAG,
                        "Falha ao configurar UART");
    ESP_RETURN_ON_ERROR(uart_set_pin(
        UART_PORT,
        CONFIG_Q5_UART_TX_GPIO,
        CONFIG_Q5_UART_RX_GPIO,
        CONFIG_Q5_UART_RTS_GPIO,
        UART_PIN_NO_CHANGE), TAG, "Falha ao configurar pinos");

    /* O driver instala sua ISR, ring buffer e fila de eventos FreeRTOS. */
    ESP_RETURN_ON_ERROR(uart_driver_install(
        UART_PORT,
        CONFIG_Q5_RX_BUFFER_SIZE,
        512,
        CONFIG_Q5_EVENT_QUEUE_SIZE,
        &uart_event_queue,
        0), TAG, "Falha ao instalar driver UART");

    /* No modo half-duplex, o RTS controla automaticamente o pino DE. */
    return uart_set_mode(UART_PORT, UART_MODE_RS485_HALF_DUPLEX);
}

void app_main(void)
{
    ESP_ERROR_CHECK(configure_uart());
    ESP_LOGI(TAG, "UART/RS-485 pronta no endereco %d", CONFIG_Q5_LOCAL_ADDRESS);

    const BaseType_t created = xTaskCreate(
        uart_event_task, "uart_events", 4096U, NULL, 6U, NULL);
    ESP_ERROR_CHECK(created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}
