
#ifndef PHOENIX_PARSER_H
#define PHOENIX_PARSER_H

#include "phoenix_protocol.h"

/* Parser states */
typedef enum
{
    PHOENIX_WAIT_SOF1 = 0,
    PHOENIX_WAIT_SOF2,
    PHOENIX_READ_HEADER,
    PHOENIX_READ_BODY

} phoenix_parser_state_t;

/* Parser return status */
typedef enum
{
    PHOENIX_PARSE_MORE = 0,
    PHOENIX_PARSE_FRAME,
    PHOENIX_PARSE_REJECTED

} phoenix_parse_status_t;

/* Parser context */
typedef struct
{
    phoenix_parser_state_t state;

    uint8_t buffer[PHOENIX_MAX_FRAME];

    size_t used;
    size_t expected;

    phoenix_result_t last_error;

} phoenix_parser_t;

/* Initialize or reset parser */
void phoenix_parser_reset(
    phoenix_parser_t *parser
);

/* Process one incoming byte */
phoenix_parse_status_t phoenix_parser_feed(
    phoenix_parser_t *parser,
    uint8_t byte,
    phoenix_packet_t *packet
);

#endif
