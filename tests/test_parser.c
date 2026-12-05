
#include <stdio.h>
#include <string.h>
#include "phoenix_parser.h"

static int check(const char *name, int condition)
{
    printf("[%s] %s\n",
           condition ? "PASS" : "FAIL",
           name);

    return condition ? 0 : 1;
}

/* Feed multiple bytes individually into parser */

static phoenix_parse_status_t feed_bytes(
    phoenix_parser_t *parser,
    const uint8_t *data,
    size_t length,
    phoenix_packet_t *packet
)
{
    phoenix_parse_status_t status =
        PHOENIX_PARSE_MORE;

    for (size_t i = 0; i < length; i++)
    {
        status = phoenix_parser_feed(
            parser,
            data[i],
            packet
        );
    }

    return status;
}

int main(void)
{
    int failures = 0;

    phoenix_parser_t parser;
    phoenix_packet_t decoded = {0};

    uint8_t buffer[PHOENIX_MAX_FRAME];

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

    /* TEST 1: Incomplete packet */

    phoenix_parser_reset(&parser);

    failures += check(
        "Incomplete packet remains pending",
        feed_bytes(
            &parser, ping, 9, &decoded
        ) == PHOENIX_PARSE_MORE &&
        parser.used == 9 &&
        parser.state == PHOENIX_READ_BODY
    );

    /* TEST 2: Complete the PING packet */

    failures += check(
        "Complete PING packet recognized",
        phoenix_parser_feed(
            &parser, ping[9], &decoded
        ) == PHOENIX_PARSE_FRAME &&
        decoded.source == PHOENIX_STM32 &&
        decoded.destination == PHOENIX_ESP32 &&
        decoded.command == PHOENIX_CMD_PING &&
        decoded.sequence == 1 &&
        decoded.length == 0 &&
        parser.state == PHOENIX_WAIT_SOF1
    );

    /* TEST 3: Noise before a valid packet */

    phoenix_parser_reset(&parser);

    const uint8_t noise[] = {
        0xFF, 0x32, 0x00, 0xA5, 0x12
    };

    failures += check(
        "Noise before packet ignored",
        feed_bytes(
            &parser, noise,
            sizeof(noise), &decoded
        ) == PHOENIX_PARSE_MORE &&
        parser.state == PHOENIX_WAIT_SOF1 &&
        feed_bytes(
            &parser, ping,
            sizeof(ping), &decoded
        ) == PHOENIX_PARSE_FRAME
    );

    /* TEST 4: Repeated SOF1 */

    phoenix_parser_reset(&parser);

    failures += check(
        "Repeated SOF1 handled",
        phoenix_parser_feed(
            &parser, 0xA5, &decoded
        ) == PHOENIX_PARSE_MORE &&
        feed_bytes(
            &parser, ping,
            sizeof(ping), &decoded
        ) == PHOENIX_PARSE_FRAME
    );

    /* TEST 5: Back-to-back packets */

    phoenix_parser_reset(&parser);

    failures += check(
        "Consecutive packets decoded",
        feed_bytes(
            &parser, ping,
            sizeof(ping), &decoded
        ) == PHOENIX_PARSE_FRAME &&
        decoded.command == PHOENIX_CMD_PING &&
        feed_bytes(
            &parser, task,
            sizeof(task), &decoded
        ) == PHOENIX_PARSE_FRAME &&
        decoded.command == PHOENIX_CMD_TASK_REQ &&
        decoded.sequence == 0x2A
    );

    /* TEST 6: SOF markers inside payload */

    phoenix_parser_reset(&parser);

    phoenix_packet_t original = {
        .source = PHOENIX_STM32,
        .destination = PHOENIX_ESP32,
        .command = PHOENIX_CMD_TASK_REQ,
        .sequence = 10,
        .length = 4,
        .payload = {0x00, 0xA5, 0x5A, 0xFF}
    };

    size_t length = phoenix_encode(
        &original, buffer, sizeof(buffer)
    );

    failures += check(
        "SOF markers inside payload accepted",
        length == 14 &&
        feed_bytes(
            &parser, buffer,
            length, &decoded
        ) == PHOENIX_PARSE_FRAME &&
        decoded.length == 4 &&
        memcmp(
            decoded.payload,
            original.payload,
            4
        ) == 0
    );

    /* TEST 7: Maximum payload */

    phoenix_parser_reset(&parser);

    original.length = PHOENIX_MAX_PAYLOAD;

    for (size_t i = 0; i < PHOENIX_MAX_PAYLOAD; i++)
    {
        original.payload[i] = (uint8_t)i;
    }

    length = phoenix_encode(
        &original, buffer, sizeof(buffer)
    );

    failures += check(
        "Maximum 74-byte frame decoded",
        length == PHOENIX_MAX_FRAME &&
        feed_bytes(
            &parser, buffer,
            length, &decoded
        ) == PHOENIX_PARSE_FRAME &&
        decoded.length == PHOENIX_MAX_PAYLOAD &&
        memcmp(
            decoded.payload,
            original.payload,
            PHOENIX_MAX_PAYLOAD
        ) == 0
    );

    /* TEST 8: CRC corruption and recovery */

    phoenix_parser_reset(&parser);

    memcpy(buffer, ping, sizeof(ping));

    buffer[9] ^= 0x01;

    failures += check(
        "CRC corruption rejected and recovered",
        feed_bytes(
            &parser, buffer,
            sizeof(ping), &decoded
        ) == PHOENIX_PARSE_REJECTED &&
        parser.last_error == PHOENIX_ERR_CRC &&
        feed_bytes(
            &parser, ping,
            sizeof(ping), &decoded
        ) == PHOENIX_PARSE_FRAME
    );

    /* TEST 9: Unsupported version */

    phoenix_parser_reset(&parser);

    memcpy(buffer, ping, sizeof(ping));

    buffer[2] = 0x02;

    failures += check(
        "Unsupported version rejected",
        feed_bytes(
            &parser, buffer, 8, &decoded
        ) == PHOENIX_PARSE_REJECTED &&
        parser.last_error == PHOENIX_ERR_VERSION &&
        parser.state == PHOENIX_WAIT_SOF1
    );

    /* TEST 10: Invalid payload length */

    phoenix_parser_reset(&parser);

    memcpy(buffer, ping, sizeof(ping));

    buffer[7] = 65;

    failures += check(
        "Invalid payload length rejected",
        feed_bytes(
            &parser, buffer, 8, &decoded
        ) == PHOENIX_PARSE_REJECTED &&
        parser.last_error == PHOENIX_ERR_LENGTH &&
        parser.state == PHOENIX_WAIT_SOF1
    );

    /* TEST 11: Partial packet and reset */

    phoenix_parser_reset(&parser);

    phoenix_parse_status_t partial =
        feed_bytes(
            &parser, ping, 6, &decoded
        );

    phoenix_parser_reset(&parser);

    failures += check(
        "Partial packet recovery after reset",
        partial == PHOENIX_PARSE_MORE &&
        parser.used == 0 &&
        parser.expected == 0 &&
        parser.state == PHOENIX_WAIT_SOF1 &&
        feed_bytes(
            &parser, ping,
            sizeof(ping), &decoded
        ) == PHOENIX_PARSE_FRAME
    );

    /* TEST 12: NULL pointer handling */

    phoenix_parser_reset(&parser);

    failures += check(
        "NULL pointers rejected",
        phoenix_parser_feed(
            NULL, 0xA5, &decoded
        ) == PHOENIX_PARSE_REJECTED &&
        phoenix_parser_feed(
            &parser, 0xA5, NULL
        ) == PHOENIX_PARSE_REJECTED &&
        parser.last_error == PHOENIX_ERR_ARGUMENT
    );

    printf("\n%d/12 tests passed\n",
           12 - failures);

    return failures ? 1 : 0;
}
