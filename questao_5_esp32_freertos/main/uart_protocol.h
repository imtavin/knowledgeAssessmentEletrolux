#ifndef UART_PROTOCOL_H
#define UART_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define UART_PROTOCOL_SOF_1 0xA5U
#define UART_PROTOCOL_SOF_2 0x5AU
#define UART_PROTOCOL_VERSION 0x01U
#define UART_PROTOCOL_BROADCAST_ADDRESS 0xFFU
#define UART_PROTOCOL_PREAMBLE_SIZE 2U
#define UART_PROTOCOL_HEADER_SIZE 8U
#define UART_PROTOCOL_MAX_PAYLOAD 64U
#define UART_PROTOCOL_PAYLOAD_OFFSET \
    (UART_PROTOCOL_PREAMBLE_SIZE + UART_PROTOCOL_HEADER_SIZE)
#define UART_PROTOCOL_MAX_FRAME_SIZE \
    (UART_PROTOCOL_PAYLOAD_OFFSET + UART_PROTOCOL_MAX_PAYLOAD + 2U)

#define UART_COMMAND_SET_SIGNED_VALUE 0x0001U
#define UART_COMMAND_ACK 0x8000U

/* Representação lógica do frame; a serialização em bytes é feita explicitamente. */
typedef struct {
    uint8_t version;       /* Versão do formato do protocolo. */
    uint8_t destination;   /* Endereço do nó ou broadcast. */
    uint8_t source;        /* Endereço de quem enviou. */
    uint8_t sequence;      /* Identifica ACK, perda e duplicata. */
    uint16_t command;      /* Comando codificado em little-endian. */
    uint16_t payload_length;
    uint8_t payload[UART_PROTOCOL_MAX_PAYLOAD];
} uart_frame_t;

typedef enum {
    UART_PARSE_IN_PROGRESS = 0,
    UART_PARSE_FRAME_READY,
    UART_PARSE_CRC_ERROR,
    UART_PARSE_LENGTH_ERROR,
    UART_PARSE_VERSION_ERROR,
    UART_PARSE_INVALID_ARGUMENT
} uart_parse_result_t;

typedef enum {
    UART_PARSER_WAIT_SOF_1 = 0,
    UART_PARSER_WAIT_SOF_2,
    UART_PARSER_READ_HEADER,
    UART_PARSER_READ_PAYLOAD,
    UART_PARSER_READ_CRC_LOW,
    UART_PARSER_READ_CRC_HIGH
} uart_parser_state_t;

/* Contexto persistente do parser incremental; não utiliza heap. */
typedef struct {
    uart_parser_state_t state;
    uart_frame_t frame;
    uint8_t header[UART_PROTOCOL_HEADER_SIZE];
    size_t header_index;
    size_t payload_index;
    uint16_t calculated_crc;
    uint16_t received_crc;
} uart_parser_t;

/* CRC-16/CCITT-FALSE: poly 0x1021, init 0xFFFF, sem reflexão. */
uint16_t uart_protocol_crc16(const uint8_t *data, size_t length);

/* encoded_length recebe o total de bytes somente quando a operação tem sucesso. */
bool uart_protocol_encode(
    const uart_frame_t *frame,
    uint8_t *encoded,
    size_t capacity,
    size_t *encoded_length);

/* Inicializa ou descarta de forma segura um frame parcial. */
void uart_parser_init(uart_parser_t *parser);

/* Consome um byte por vez; publica o frame somente após validar o CRC. */
uart_parse_result_t uart_parser_consume(
    uart_parser_t *parser,
    uint8_t byte,
    uart_frame_t *completed_frame);

bool uart_protocol_is_for_device(const uart_frame_t *frame, uint8_t local_address);

/* Serialização explícita mantém valores negativos independentes da arquitetura. */
bool uart_payload_write_i32_le(
    uint8_t *payload, size_t capacity, size_t *offset, int32_t value);

bool uart_payload_read_i32_le(
    const uint8_t *payload, size_t length, size_t *offset, int32_t *value);

#endif
