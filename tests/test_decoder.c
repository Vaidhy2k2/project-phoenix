
#include <stdio.h>
#include <string.h>
#include "phoenix_protocol.h"

static int check(const char *name, int condition)
{
    printf("[%s] %s\n",
           condition ? "PASS" : "FAIL",
           name);

    return condition ? 0 : 1;
}

int main(void)
{
    int failures = 0;

    phoenix_packet_t decoded = {0};

    uint8_t buffer[PHOENIX_MAX_FRAME + 1] = {0};

    const uint8_t ping[] = {
        0xA5, 0x5A, 0x01, 0x01, 0x02,
        0x01, 0x01, 0x00, 0x08, 0x88
    };

    const uint8_t task[] = {
        0xA5, 0x5A, 0x01, 0x01, 0x02,
        0x05, 0x2A, 0x03,
        0x00, 0xA5, 0xFF,
        0xBE, 0xDD
    };

    /* TEST 1: Valid PING packet */

    failures += check(
        "Valid PING packet",
        phoenix_decode(
            ping, sizeof(ping), &decoded
        ) == PHOENIX_OK &&
        decoded.source == PHOENIX_STM32 &&
        decoded.destination == PHOENIX_ESP32 &&
        decoded.command == PHOENIX_CMD_PING &&
        decoded.sequence == 1 &&
        decoded.length == 0
    );

    /* TEST 2: Valid packet with payload */

    failures += check(
        "Valid packet with payload",
        phoenix_decode(
            task, sizeof(task), &decoded
        ) == PHOENIX_OK &&
        decoded.source == PHOENIX_STM32 &&
        decoded.destination == PHOENIX_ESP32 &&
        decoded.command == PHOENIX_CMD_TASK_REQ &&
        decoded.sequence == 0x2A &&
        decoded.length == 3 &&
        decoded.payload[0] == 0x00 &&
        decoded.payload[1] == 0xA5 &&
        decoded.payload[2] == 0xFF
    );

    /* TEST 3: Maximum payload */

    phoenix_packet_t original = {
        .source = PHOENIX_STM32,
        .destination = PHOENIX_ESP32,
        .command = PHOENIX_CMD_TASK_REQ,
        .sequence = 0x2A,
        .length = PHOENIX_MAX_PAYLOAD
    };

    for (size_t i = 0; i < PHOENIX_MAX_PAYLOAD; i++)
    {
        original.payload[i] = (uint8_t)i;
    }

    size_t encoded_length = phoenix_encode(
        &original, buffer, sizeof(buffer)
    );

    failures += check(
        "Maximum payload: 64 bytes",
        encoded_length == PHOENIX_MAX_FRAME &&
        phoenix_decode(
            buffer, encoded_length, &decoded
        ) == PHOENIX_OK &&
        decoded.source == original.source &&
        decoded.destination == original.destination &&
        decoded.command == original.command &&
        decoded.sequence == original.sequence &&
        decoded.length == PHOENIX_MAX_PAYLOAD &&
        memcmp(
            decoded.payload,
            original.payload,
            PHOENIX_MAX_PAYLOAD
        ) == 0
    );

    /* Save the last valid decoded packet */

    unsigned char saved[sizeof(decoded)];
    memcpy(saved, &decoded, sizeof(decoded));

    /* TEST 4: Corrupted CRC */

    memcpy(buffer, ping, sizeof(ping));
    buffer[9] ^= 0x01;

    failures += check(
        "Corrupted CRC rejected",
        phoenix_decode(
            buffer, sizeof(ping), &decoded
        ) == PHOENIX_ERR_CRC
    );

    /* TEST 5: Corrupted payload */

    memcpy(buffer, task, sizeof(task));
    buffer[8] ^= 0x01;

    failures += check(
        "Corrupted payload rejected",
        phoenix_decode(
            buffer, sizeof(task), &decoded
        ) == PHOENIX_ERR_CRC
    );

    /* TEST 6: Incorrect SOF */

    memcpy(buffer, ping, sizeof(ping));
    buffer[0] = 0xFF;

    failures += check(
        "Incorrect SOF rejected",
        phoenix_decode(
            buffer, sizeof(ping), &decoded
        ) == PHOENIX_ERR_SOF
    );

    /* TEST 7: Unsupported version */

    memcpy(buffer, ping, sizeof(ping));
    buffer[2] = 0x02;

    failures += check(
        "Unsupported version rejected",
        phoenix_decode(
            buffer, sizeof(ping), &decoded
        ) == PHOENIX_ERR_VERSION
    );

    /* TEST 8: Invalid payload length */

    memcpy(buffer, ping, sizeof(ping));
    buffer[7] = 65;

    failures += check(
        "Invalid payload length rejected",
        phoenix_decode(
            buffer, sizeof(ping), &decoded
        ) == PHOENIX_ERR_LENGTH
    );

    /* TEST 9: Truncated packet */

    failures += check(
        "Truncated packet rejected",
        phoenix_decode(
            task, sizeof(task) - 1, &decoded
        ) == PHOENIX_ERR_SIZE
    );

    /* TEST 10: Extra bytes */

    memcpy(buffer, ping, sizeof(ping));
    buffer[sizeof(ping)] = 0xFF;

    failures += check(
        "Extra bytes rejected",
        phoenix_decode(
            buffer, sizeof(ping) + 1, &decoded
        ) == PHOENIX_ERR_SIZE
    );

    /* TEST 11: NULL input buffer */

    failures += check(
        "NULL input buffer rejected",
        phoenix_decode(
            NULL, sizeof(ping), &decoded
        ) == PHOENIX_ERR_ARGUMENT
    );

    /* TEST 12: NULL output packet */

    failures += check(
        "NULL output packet rejected",
        phoenix_decode(
            ping, sizeof(ping), NULL
        ) == PHOENIX_ERR_ARGUMENT
    );

    /* TEST 13: Output remains unchanged */

    failures += check(
        "Output preserved after rejection",
        memcmp(
            &decoded, saved, sizeof(decoded)
        ) == 0
    );

    printf("\n%d/13 tests passed\n",
           13 - failures);

    return failures ? 1 : 0;
}
