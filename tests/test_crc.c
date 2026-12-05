
#include <stdio.h>
#include "phoenix_protocol.h"

static int test(
    const char *name,
    const uint8_t *data,
    size_t length,
    uint16_t expected
)
{
    uint16_t actual = phoenix_crc16(data, length);

    int pass = (actual == expected);

    printf(
        "[%s] %s: 0x%04X (expected 0x%04X)\n",
        pass ? "PASS" : "FAIL",
        name,
        (unsigned)actual,
        (unsigned)expected
    );

    return !pass;
}

int main(void)
{
    const uint8_t standard[] = "123456789";

    const uint8_t ping[] = {
        0x01, 0x01, 0x02,
        0x01, 0x01, 0x00
    };

    const uint8_t corrupted[] = {
        0x01, 0x01, 0x03,
        0x01, 0x01, 0x00
    };

    int failures = 0;

    failures += test(
        "Standard vector",
        standard,
        sizeof(standard) - 1,
        0x29B1
    );

    failures += test(
        "PING header",
        ping,
        sizeof(ping),
        0x0888
    );

    failures += test(
        "Corrupted header",
        corrupted,
        sizeof(corrupted),
        0x7E3C
    );

    failures += test(
        "Empty input",
        NULL,
        0,
        0xFFFF
    );

    printf("\n%d/4 tests passed\n", 4 - failures);

    return failures ? 1 : 0;
}
