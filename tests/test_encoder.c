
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

    uint8_t buffer[PHOENIX_MAX_FRAME] = {0};

    phoenix_packet_t packet = {
        .source = PHOENIX_STM32,
        .destination = PHOENIX_ESP32,
        .command = PHOENIX_CMD_PING,
        .sequence = 1,
        .length = 0
    };

    /* TEST 1: Empty PING packet */

    const uint8_t expected_ping[] = {
        0xA5, 0x5A, 0x01, 0x01, 0x02,
        0x01, 0x01, 0x00, 0x08, 0x88
    };

    size_t length = phoenix_encode(
        &packet,
        buffer,
        sizeof(buffer)
    );

    failures += check(
        "PING packet encoding",
        length == sizeof(expected_ping) &&
        memcmp(buffer, expected_ping,
               sizeof(expected_ping)) == 0
    );

    printf("Encoded PING: ");

    for (size_t i = 0; i < length; i++)
    {
        printf("%02X ", (unsigned)buffer[i]);
    }

    printf("\n");

    /* TEST 2: Packet with payload */

    packet.command = PHOENIX_CMD_TASK_REQ;
    packet.sequence = 0x2A;
    packet.length = 3;

    packet.payload[0] = 0x00;
    packet.payload[1] = 0xA5;
    packet.payload[2] = 0xFF;

    const uint8_t expected_payload[] = {
        0xA5, 0x5A, 0x01, 0x01, 0x02,
        0x05, 0x2A, 0x03,
        0x00, 0xA5, 0xFF,
        0xBE, 0xDD
    };

    length = phoenix_encode(
        &packet,
        buffer,
        sizeof(buffer)
    );

    failures += check(
        "Packet with payload",
        length == sizeof(expected_payload) &&
        memcmp(buffer, expected_payload,
               sizeof(expected_payload)) == 0
    );

    /* TEST 3: Maximum payload size */

    packet.length = PHOENIX_MAX_PAYLOAD;

    for (size_t i = 0; i < PHOENIX_MAX_PAYLOAD; i++)
    {
        packet.payload[i] = (uint8_t)i;
    }

    length = phoenix_encode(
        &packet,
        buffer,
        sizeof(buffer)
    );

    const uint8_t expected_header[] = {
        0xA5, 0x5A, 0x01, 0x01,
        0x02, 0x05, 0x2A, 0x40
    };

    failures += check(
        "Maximum payload: 64 bytes",
        length == PHOENIX_MAX_FRAME &&
        memcmp(buffer, expected_header,
               sizeof(expected_header)) == 0 &&
        memcmp(&buffer[8], packet.payload,
               PHOENIX_MAX_PAYLOAD) == 0 &&
        buffer[72] == 0x5C &&
        buffer[73] == 0xA7
    );

    /* TEST 4: Insufficient buffer */

    failures += check(
        "Insufficient buffer rejected",
        phoenix_encode(&packet, buffer, 73) == 0
    );

    /* TEST 5: Invalid payload length */

    packet.length = 65;

    failures += check(
        "Invalid payload length rejected",
        phoenix_encode(
            &packet, buffer, sizeof(buffer)
        ) == 0
    );

    packet.length = 0;

    /* TEST 6: NULL packet pointer */

    failures += check(
        "NULL packet pointer rejected",
        phoenix_encode(
            NULL, buffer, sizeof(buffer)
        ) == 0
    );

    /* TEST 7: NULL buffer pointer */

    failures += check(
        "NULL buffer pointer rejected",
        phoenix_encode(
            &packet, NULL, sizeof(buffer)
        ) == 0
    );

    printf("\n%d/7 tests passed\n", 7 - failures);

    return failures ? 1 : 0;
}
