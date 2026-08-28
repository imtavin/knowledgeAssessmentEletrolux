#include "uart_protocol.h"

#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "Falha linha %d: %s\n", __LINE__, #condition); \
        ++failures; \
    } \
} while (0)

static uart_parse_result_t feed(
    uart_parser_t *parser, const uint8_t *data, size_t length, uart_frame_t *frame)
{
    uart_parse_result_t result = UART_PARSE_IN_PROGRESS;
    for (size_t index = 0U; index < length; ++index) {
        result = uart_parser_consume(parser, data[index], frame);
    }
    return result;
}

static size_t make_signed_frame(int32_t value, uint8_t *encoded)
{
    uart_frame_t frame = {
        .version = UART_PROTOCOL_VERSION,
        .destination = 1U,
        .source = 2U,
        .sequence = 7U,
        .command = UART_COMMAND_SET_SIGNED_VALUE,
    };
    size_t offset = 0U;
    size_t length = 0U;

    CHECK(uart_payload_write_i32_le(
        frame.payload, sizeof(frame.payload), &offset, value));
    frame.payload_length = (uint16_t)offset;
    CHECK(uart_protocol_encode(
        &frame, encoded, UART_PROTOCOL_MAX_FRAME_SIZE, &length));
    return length;
}

static void test_crc_and_complete_frame(void)
{
    static const uint8_t vector[] = "123456789";
    uint8_t encoded[UART_PROTOCOL_MAX_FRAME_SIZE];
    uart_parser_t parser;
    uart_frame_t received;
    int32_t value = 0;
    size_t offset = 0U;
    const size_t length = make_signed_frame(-1234567, encoded);

    CHECK(uart_protocol_crc16(vector, sizeof(vector) - 1U) == 0x29B1U);
    uart_parser_init(&parser);
    CHECK(feed(&parser, encoded, length, &received) == UART_PARSE_FRAME_READY);
    CHECK(received.command == UART_COMMAND_SET_SIGNED_VALUE);
    CHECK(received.sequence == 7U);
    CHECK(uart_payload_read_i32_le(
        received.payload, received.payload_length, &offset, &value));
    CHECK(value == -1234567);
    CHECK(uart_protocol_is_for_device(&received, 1U));
    CHECK(!uart_protocol_is_for_device(&received, 3U));
    received.destination = UART_PROTOCOL_BROADCAST_ADDRESS;
    CHECK(uart_protocol_is_for_device(&received, 3U));
}

static void test_maximum_payload_and_resynchronization(void)
{
    uart_frame_t frame = {
        .version = UART_PROTOCOL_VERSION,
        .destination = 1U,
        .source = 2U,
        .sequence = 8U,
        .command = 0x1234U,
        .payload_length = UART_PROTOCOL_MAX_PAYLOAD,
    };
    uint8_t encoded[UART_PROTOCOL_MAX_FRAME_SIZE];
    const uint8_t garbage[] = {0x00U, UART_PROTOCOL_SOF_1,
                               UART_PROTOCOL_SOF_1};
    size_t encoded_length = 0U;
    uart_parser_t parser;
    uart_frame_t received;

    for (size_t index = 0U; index < UART_PROTOCOL_MAX_PAYLOAD; ++index) {
        frame.payload[index] = (uint8_t)index;
    }

    CHECK(uart_protocol_encode(
        &frame, encoded, sizeof(encoded), &encoded_length));
    CHECK(encoded_length == UART_PROTOCOL_MAX_FRAME_SIZE);

    /* O segundo 0xA5 deve manter o parser pronto para o SOF completo. */
    uart_parser_init(&parser);
    CHECK(feed(&parser, garbage, sizeof(garbage), &received) ==
          UART_PARSE_IN_PROGRESS);
    CHECK(feed(&parser, encoded, encoded_length, &received) ==
          UART_PARSE_FRAME_READY);
    CHECK(received.payload_length == UART_PROTOCOL_MAX_PAYLOAD);
    CHECK(memcmp(received.payload, frame.payload, UART_PROTOCOL_MAX_PAYLOAD) == 0);

    /* Payload vazio percorre diretamente os estados de leitura do CRC. */
    frame.payload_length = 0U;
    CHECK(uart_protocol_encode(
        &frame, encoded, sizeof(encoded), &encoded_length));
    uart_parser_init(&parser);
    CHECK(feed(&parser, encoded, encoded_length, &received) ==
          UART_PARSE_FRAME_READY);
    CHECK(received.payload_length == 0U);
}

static void test_corruption_is_rejected(void)
{
    uint8_t encoded[UART_PROTOCOL_MAX_FRAME_SIZE];
    uart_parser_t parser;
    uart_frame_t received;
    const size_t length = make_signed_frame(42, encoded);

    /* Altera somente o payload; o CRC recebido permanece o original. */
    encoded[UART_PROTOCOL_PAYLOAD_OFFSET] ^= 0x01U;
    uart_parser_init(&parser);
    CHECK(feed(&parser, encoded, length, &received) == UART_PARSE_CRC_ERROR);
}

static void test_invalid_header_and_buffers(void)
{
    const uint8_t oversized_header[] = {
        UART_PROTOCOL_SOF_1, UART_PROTOCOL_SOF_2,
        UART_PROTOCOL_VERSION, 1U, 2U, 3U, 1U, 0U, 65U, 0U,
    };
    const uint8_t invalid_version_header[] = {
        UART_PROTOCOL_SOF_1, UART_PROTOCOL_SOF_2,
        2U, 1U, 2U, 3U, 1U, 0U, 0U, 0U,
    };
    uart_parser_t parser;
    uart_frame_t received;
    uint8_t payload[4];
    size_t offset = 1U;
    int32_t value;

    uart_parser_init(&parser);
    CHECK(feed(&parser, oversized_header, sizeof(oversized_header), &received) ==
          UART_PARSE_LENGTH_ERROR);
    uart_parser_init(&parser);
    CHECK(feed(&parser, invalid_version_header,
               sizeof(invalid_version_header), &received) ==
          UART_PARSE_VERSION_ERROR);
    CHECK(!uart_payload_write_i32_le(payload, sizeof(payload), &offset, 10));
    offset = 1U;
    CHECK(!uart_payload_read_i32_le(payload, sizeof(payload), &offset, &value));
    CHECK(uart_parser_consume(NULL, 0U, &received) == UART_PARSE_INVALID_ARGUMENT);
}

int main(void)
{
    test_crc_and_complete_frame();
    test_maximum_payload_and_resynchronization();
    test_corruption_is_rejected();
    test_invalid_header_and_buffers();
    printf("Questao 5: %s\n", failures == 0 ? "testes aprovados" : "falhas");
    return failures == 0 ? 0 : 1;
}
