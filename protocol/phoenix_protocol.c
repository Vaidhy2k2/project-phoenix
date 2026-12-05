
#include "phoenix_protocol.h"

/* =========================================
 * CRC-16/CCITT-FALSE
 * ========================================= */

uint16_t phoenix_crc16(
    const uint8_t *data,
    size_t length
)
{
    uint16_t crc = 0xFFFF;

    for (size_t i = 0; i < length; i++)
    {
        crc ^= (uint16_t)data[i] << 8;

        for (int bit = 0; bit < 8; bit++)
        {
            if (crc & 0x8000)
            {
                crc = (uint16_t)(
                    (crc << 1) ^ 0x1021
                );
            }
            else
            {
                crc = (uint16_t)(crc << 1);
            }
        }
    }

    return crc;
}

/* =========================================
 * PACKET ENCODER
 * ========================================= */

size_t phoenix_encode(
    const phoenix_packet_t *packet,
    uint8_t *buffer,
    size_t buffer_size
)
{
    /* Validate pointers */
    if (packet == NULL || buffer == NULL)
    {
        return 0;
    }

    /* Validate payload length */
    if (packet->length > PHOENIX_MAX_PAYLOAD)
    {
        return 0;
    }

    size_t frame_size =
        PHOENIX_MIN_FRAME + packet->length;

    /* Validate output buffer capacity */
    if (buffer_size < frame_size)
    {
        return 0;
    }

    /* Construct frame header */
    buffer[0] = PHOENIX_SOF1;
    buffer[1] = PHOENIX_SOF2;
    buffer[2] = PHOENIX_VERSION;
    buffer[3] = packet->source;
    buffer[4] = packet->destination;
    buffer[5] = packet->command;
    buffer[6] = packet->sequence;
    buffer[7] = packet->length;

    /* Copy payload */
    for (size_t i = 0; i < packet->length; i++)
    {
        buffer[8 + i] = packet->payload[i];
    }

    /* Calculate CRC over header and payload */
    uint16_t crc = phoenix_crc16(
        &buffer[2],
        6 + packet->length
    );

    /* Append CRC: high byte first */
    buffer[8 + packet->length] =
        (uint8_t)(crc >> 8);

    buffer[9 + packet->length] =
        (uint8_t)(crc & 0xFF);

    return frame_size;
}

/* =========================================
 * PACKET DECODER
 * ========================================= */

phoenix_result_t phoenix_decode(
    const uint8_t *buffer,
    size_t buffer_size,
    phoenix_packet_t *packet
)
{
    /* Validate pointers */
    if (buffer == NULL || packet == NULL)
    {
        return PHOENIX_ERR_ARGUMENT;
    }

    /* Validate frame size */
    if (buffer_size < PHOENIX_MIN_FRAME ||
        buffer_size > PHOENIX_MAX_FRAME)
    {
        return PHOENIX_ERR_SIZE;
    }

    /* Validate start of frame */
    if (buffer[0] != PHOENIX_SOF1 ||
        buffer[1] != PHOENIX_SOF2)
    {
        return PHOENIX_ERR_SOF;
    }

    /* Validate protocol version */
    if (buffer[2] != PHOENIX_VERSION)
    {
        return PHOENIX_ERR_VERSION;
    }

    /* Extract payload length */
    uint8_t payload_length = buffer[7];

    /* Validate payload length */
    if (payload_length > PHOENIX_MAX_PAYLOAD)
    {
        return PHOENIX_ERR_LENGTH;
    }

    /* Verify complete frame size */
    size_t expected_size =
        PHOENIX_MIN_FRAME + payload_length;

    if (buffer_size != expected_size)
    {
        return PHOENIX_ERR_SIZE;
    }

    /* Reconstruct received CRC */
    uint16_t received_crc =
        ((uint16_t)buffer[8 + payload_length] << 8) |
        buffer[9 + payload_length];

    /* Independently calculate CRC */
    uint16_t calculated_crc = phoenix_crc16(
        &buffer[2],
        6 + payload_length
    );

    /* Reject corrupted frame */
    if (received_crc != calculated_crc)
    {
        return PHOENIX_ERR_CRC;
    }

    /* Reconstruct packet */
    phoenix_packet_t decoded = {0};

    decoded.source      = buffer[3];
    decoded.destination = buffer[4];
    decoded.command     = buffer[5];
    decoded.sequence    = buffer[6];
    decoded.length      = payload_length;

    /* Extract payload */
    for (size_t i = 0; i < payload_length; i++)
    {
        decoded.payload[i] = buffer[8 + i];
    }

    /* Return validated packet */
    *packet = decoded;

    return PHOENIX_OK;
}
