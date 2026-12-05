
#ifndef PHOENIX_PROTOCOL_H
#define PHOENIX_PROTOCOL_H

#include <stdint.h>
#include <stddef.h>

/* Protocol constants */
#define PHOENIX_SOF1         0xA5
#define PHOENIX_SOF2         0x5A
#define PHOENIX_VERSION      0x01

#define PHOENIX_MAX_PAYLOAD  64
#define PHOENIX_MIN_FRAME    10
#define PHOENIX_MAX_FRAME    74

/* Device addresses */
#define PHOENIX_STM32        0x01
#define PHOENIX_ESP32        0x02
#define PHOENIX_ESP8266      0x03
#define PHOENIX_ESP32_CAM    0x04
#define PHOENIX_HOST         0x05

/* Command identifiers */
#define PHOENIX_CMD_PING         0x01
#define PHOENIX_CMD_PONG         0x02
#define PHOENIX_CMD_STATUS_REQ   0x03
#define PHOENIX_CMD_STATUS_RESP  0x04
#define PHOENIX_CMD_TASK_REQ     0x05
#define PHOENIX_CMD_TASK_RESP    0x06
#define PHOENIX_CMD_ACK          0x07
#define PHOENIX_CMD_NACK         0x08
#define PHOENIX_CMD_ERROR        0xFF

/* Packet structure */
typedef struct
{
    uint8_t source;
    uint8_t destination;
    uint8_t command;
    uint8_t sequence;
    uint8_t length;
    uint8_t payload[PHOENIX_MAX_PAYLOAD];

} phoenix_packet_t;

/* Decoder result codes */
typedef enum
{
    PHOENIX_OK = 0,
    PHOENIX_ERR_ARGUMENT,
    PHOENIX_ERR_SIZE,
    PHOENIX_ERR_SOF,
    PHOENIX_ERR_VERSION,
    PHOENIX_ERR_LENGTH,
    PHOENIX_ERR_CRC

} phoenix_result_t;

/* CRC function */
uint16_t phoenix_crc16(
    const uint8_t *data,
    size_t length
);

/* Packet encoder */
size_t phoenix_encode(
    const phoenix_packet_t *packet,
    uint8_t *buffer,
    size_t buffer_size
);

/* Packet decoder */
phoenix_result_t phoenix_decode(
    const uint8_t *buffer,
    size_t buffer_size,
    phoenix_packet_t *packet
);

#endif
