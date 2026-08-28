# Question 5 - Robust UART with ESP32, FreeRTOS, and RS-485

## Physical layer

A standard TTL UART is point-to-point; connecting multiple TX outputs causes bus contention. For more than two boards, this solution uses half-duplex RS-485 transceivers:

- differential bus pair, terminated only at both ends;
- biasing selected according to the transceiver and topology;
- only one transmitter enabled at a time;
- documented master/slave control or arbitration;
- unique address per board, with \`0xFF\` reserved for broadcast;
- ESP32 RTS connected to the transceiver DE input.

The example selects \`UART_MODE_RS485_HALF_DUPLEX\`, in which the driver controls RTS/DE during transmission.

## Message format

| Field | Bytes | Purpose |
| --- | ---: | --- |
| SOF | 2 | \`A5 5A\`, synchronization |
| Version | 1 | Protocol evolution |
| Destination | 1 | Node or broadcast |
| Source | 1 | Transmitter |
| Sequence | 1 | Loss and duplicate detection |
| Command | 2 | Little-endian command code |
| Length | 2 | Payload from 0 to 64 bytes |
| Payload | 0..64 | Command data |
| CRC-16 | 2 | CCITT-FALSE over header and payload |

The parser validates version and length before writing to the buffer and publishes a frame only after CRC validation. Positive and negative values use explicit little-endian \`int32_t\` encoding. A C \`struct\` is never transmitted directly, avoiding dependencies on padding, alignment, and endianness.

## Delivery and validity

CRC proves integrity, not delivery. The example replies with an ACK carrying the same sequence number for unicast frames. A production implementation should complete the transmit state machine with:

- a timeout based on baud rate, maximum frame length, turnaround time, and worst-case latency;
- a limited retry count and backoff;
- a sequence cache to avoid executing a retransmission twice;
- a reason-coded NACK for invalid command, length, range, or state;
- counters for CRC, timeout, duplicate, overrun, framing, and parity errors;
- idempotent commands whenever possible.

Broadcast frames do not receive an ACK because simultaneous responses from multiple nodes would collide. CRC provides neither authenticity nor confidentiality; if those are requirements, the protocol needs a MAC or encryption and key management.

## Interrupts and concurrency

In ESP-IDF, \`uart_driver_install()\` installs the official ISR, RX ring buffer, and FreeRTOS event queue. The interrupt handler therefore remains short: it drains data from the peripheral and reports \`UART_DATA\`, overflow, parity, or framing events. The \`uart_events\` task receives these events, reads the ring buffer, and feeds the parser.

This separation keeps parsing, logging, allocation, and waiting outside the ISR. On overflow, the implementation discards the partial stream, resets the queue and buffer, and restarts frame search; continuing a truncated frame could publish incorrect data.

Parser states:

\`WAIT_SOF_1 -> WAIT_SOF_2 -> READ_HEADER -> READ_PAYLOAD -> READ_CRC_LOW -> READ_CRC_HIGH\`

Garbage bytes before SOF are ignored. A second \`0xA5\` while waiting for \`0x5A\` preserves the chance of synchronization. After an error, the parser returns to its initial state without accessing outside the fixed buffer.

A configurable timeout, defaulting to \`100 ms\`, discards partial frames when transmission is interrupted. Without this limit, the beginning of the next message could be interpreted as a continuation of an incomplete payload, delaying resynchronization.

## Example semantic validation

Command \`0x0001\` requires exactly four bytes, decodes a signed integer, and only then returns a successful ACK. An incorrect length or unknown command produces an error status. Before executing a real command, the application must also validate range, permissions, and the equipment's current state.

## Build with ESP-IDF

\`\`\`sh
idf.py set-target esp32
idf.py menuconfig
idf.py build
idf.py -p PORT flash monitor
\`\`\`

Options are available in the project-specific \`menuconfig\` section. Adjust controller, pins, node address, baud rate, timeout, and buffers to match the PCB. The log console must not use the same UART selected for the bus.

## Tests

\`test/test_uart_protocol.c\` verifies:

- the known vector \`123456789 -> CRC 0x29B1\`;
- complete encode and parse operations;
- a negative \`int32_t\` value;
- payload corruption;
- maximum-size and empty payloads;
- excessive length, unsupported version, and buffer limits;
- unicast, broadcast, and recovery after garbage bytes.

The driver, transceiver, termination, collisions, timeout, and retry behavior require integration testing with at least three nodes and error injection. Integration reference: [ESP-IDF UART documentation](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/uart.html).
