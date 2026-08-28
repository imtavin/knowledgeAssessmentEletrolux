#include "uart_protocol.h"

#include <limits.h>
#include <string.h>

#define CRC16_CCITT_INITIAL 0xFFFFU
#define CRC16_CCITT_POLYNOMIAL 0x1021U

static uint16_t crc16_update(uint16_t crc, uint8_t byte)
{
    crc ^= (uint16_t)((uint16_t)byte << 8U);
    for (uint8_t bit = 0U; bit < 8U; ++bit) {
        const uint32_t shifted = (uint32_t)crc << 1U;
        crc = (uint16_t)(((crc & 0x8000U) != 0U)
            ? (shifted ^ (uint32_t)CRC16_CCITT_POLYNOMIAL)
            : shifted);
    }
    return crc;
}

static uint16_t read_u16_le(const uint8_t *bytes)
{
    return (uint16_t)((uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8U));
}

static void write_u16_le(uint8_t *bytes, uint16_t value)
{
    bytes[0] = (uint8_t)(value & 0xFFU);
    bytes[1] = (uint8_t)(value >> 8U);
}

uint16_t uart_protocol_crc16(const uint8_t *data, size_t length)
{
    uint16_t crc = CRC16_CCITT_INITIAL;
    if ((data == NULL) && (length != 0U)) {
        return 0U;
    }
    for (size_t index = 0U; index < length; ++index) {
        crc = crc16_update(crc, data[index]);
    }
    return crc;
}

bool uart_protocol_encode(
    const uart_frame_t *frame,
    uint8_t *encoded,
    size_t capacity,
    size_t *encoded_length)
{
    if ((frame == NULL) || (encoded == NULL) || (encoded_length == NULL) ||
        (frame->version != UART_PROTOCOL_VERSION) ||
        (frame->payload_length > UART_PROTOCOL_MAX_PAYLOAD)) {
        return false;
    }

    const size_t required = UART_PROTOCOL_PAYLOAD_OFFSET +
                            frame->payload_length + 2U;
    if (capacity < required) {
        return false;
    }

    encoded[0] = UART_PROTOCOL_SOF_1;
    encoded[1] = UART_PROTOCOL_SOF_2;
    encoded[2] = frame->version;
    encoded[3] = frame->destination;
    encoded[4] = frame->source;
    encoded[5] = frame->sequence;
    write_u16_le(&encoded[6], frame->command);
    write_u16_le(&encoded[8], frame->payload_length);
    if (frame->payload_length > 0U) {
        memcpy(&encoded[UART_PROTOCOL_PAYLOAD_OFFSET],
               frame->payload, frame->payload_length);
    }

    /* O CRC cobre cabeçalho e payload, mas não os bytes de sincronismo. */
    const uint16_t crc = uart_protocol_crc16(
        &encoded[2], UART_PROTOCOL_HEADER_SIZE + frame->payload_length);
    write_u16_le(&encoded[UART_PROTOCOL_PAYLOAD_OFFSET + frame->payload_length],
                 crc);
    *encoded_length = required;
    return true;
}

static void parser_reset(uart_parser_t *parser)
{
    memset(parser, 0, sizeof(*parser));
    parser->state = UART_PARSER_WAIT_SOF_1;
    parser->calculated_crc = CRC16_CCITT_INITIAL;
}

void uart_parser_init(uart_parser_t *parser)
{
    if (parser != NULL) {
        parser_reset(parser);
    }
}

static uart_parse_result_t parser_finish_header(uart_parser_t *parser)
{
    parser->frame.version = parser->header[0];
    parser->frame.destination = parser->header[1];
    parser->frame.source = parser->header[2];
    parser->frame.sequence = parser->header[3];
    parser->frame.command = read_u16_le(&parser->header[4]);
    parser->frame.payload_length = read_u16_le(&parser->header[6]);

    if (parser->frame.version != UART_PROTOCOL_VERSION) {
        parser_reset(parser);
        return UART_PARSE_VERSION_ERROR;
    }
    if (parser->frame.payload_length > UART_PROTOCOL_MAX_PAYLOAD) {
        parser_reset(parser);
        return UART_PARSE_LENGTH_ERROR;
    }

    parser->state = parser->frame.payload_length == 0U
        ? UART_PARSER_READ_CRC_LOW
        : UART_PARSER_READ_PAYLOAD;
    return UART_PARSE_IN_PROGRESS;
}

uart_parse_result_t uart_parser_consume(
    uart_parser_t *parser,
    uint8_t byte,
    uart_frame_t *completed_frame)
{
    if ((parser == NULL) || (completed_frame == NULL)) {
        return UART_PARSE_INVALID_ARGUMENT;
    }

    switch (parser->state) {
    case UART_PARSER_WAIT_SOF_1:
        if (byte == UART_PROTOCOL_SOF_1) {
            parser->state = UART_PARSER_WAIT_SOF_2;
        }
        break;

    case UART_PARSER_WAIT_SOF_2:
        if (byte == UART_PROTOCOL_SOF_2) {
            parser->state = UART_PARSER_READ_HEADER;
            parser->header_index = 0U;
            parser->calculated_crc = CRC16_CCITT_INITIAL;
        } else if (byte != UART_PROTOCOL_SOF_1) {
            parser->state = UART_PARSER_WAIT_SOF_1;
        }
        break;

    case UART_PARSER_READ_HEADER:
        parser->header[parser->header_index++] = byte;
        parser->calculated_crc = crc16_update(parser->calculated_crc, byte);
        if (parser->header_index == UART_PROTOCOL_HEADER_SIZE) {
            return parser_finish_header(parser);
        }
        break;

    case UART_PARSER_READ_PAYLOAD:
        parser->frame.payload[parser->payload_index++] = byte;
        parser->calculated_crc = crc16_update(parser->calculated_crc, byte);
        if (parser->payload_index == parser->frame.payload_length) {
            parser->state = UART_PARSER_READ_CRC_LOW;
        }
        break;

    case UART_PARSER_READ_CRC_LOW:
        parser->received_crc = byte;
        parser->state = UART_PARSER_READ_CRC_HIGH;
        break;

    case UART_PARSER_READ_CRC_HIGH: {
        parser->received_crc |= (uint16_t)((uint16_t)byte << 8U);
        if (parser->received_crc != parser->calculated_crc) {
            parser_reset(parser);
            return UART_PARSE_CRC_ERROR;
        }

        const uart_frame_t valid_frame = parser->frame;
        parser_reset(parser);
        *completed_frame = valid_frame;
        return UART_PARSE_FRAME_READY;
    }

    default:
        parser_reset(parser);
        return UART_PARSE_INVALID_ARGUMENT;
    }

    return UART_PARSE_IN_PROGRESS;
}

bool uart_protocol_is_for_device(const uart_frame_t *frame, uint8_t local_address)
{
    return (frame != NULL) &&
           ((frame->destination == local_address) ||
            (frame->destination == UART_PROTOCOL_BROADCAST_ADDRESS));
}

bool uart_payload_write_i32_le(
    uint8_t *payload, size_t capacity, size_t *offset, int32_t value)
{
    if ((payload == NULL) || (offset == NULL) || (*offset > capacity) ||
        ((capacity - *offset) < 4U)) {
        return false;
    }

    const uint32_t raw = (uint32_t)value;
    payload[*offset] = (uint8_t)(raw & 0xFFU);
    payload[*offset + 1U] = (uint8_t)((raw >> 8U) & 0xFFU);
    payload[*offset + 2U] = (uint8_t)((raw >> 16U) & 0xFFU);
    payload[*offset + 3U] = (uint8_t)(raw >> 24U);
    *offset += 4U;
    return true;
}

bool uart_payload_read_i32_le(
    const uint8_t *payload, size_t length, size_t *offset, int32_t *value)
{
    if ((payload == NULL) || (offset == NULL) || (value == NULL) ||
        (*offset > length) || ((length - *offset) < 4U)) {
        return false;
    }

    const uint32_t raw = (uint32_t)payload[*offset]
        | ((uint32_t)payload[*offset + 1U] << 8U)
        | ((uint32_t)payload[*offset + 2U] << 16U)
        | ((uint32_t)payload[*offset + 3U] << 24U);

    /* Evita depender de conversão implementation-defined para números negativos. */
    *value = raw <= (uint32_t)INT32_MAX
        ? (int32_t)raw
        : -1 - (int32_t)(UINT32_MAX - raw);
    *offset += 4U;
    return true;
}
