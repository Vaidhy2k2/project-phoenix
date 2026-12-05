
#include "phoenix_parser.h"

/* Reset parser to initial state */

void phoenix_parser_reset(
    phoenix_parser_t *parser
)
{
    if (parser == NULL)
    {
        return;
    }

    parser->state = PHOENIX_WAIT_SOF1;
    parser->used = 0;
    parser->expected = 0;
    parser->last_error = PHOENIX_OK;
}

/* Reject a frame and preserve error code */

static phoenix_parse_status_t reject(
    phoenix_parser_t *parser,
    phoenix_result_t error
)
{
    phoenix_parser_reset(parser);

    parser->last_error = error;

    return PHOENIX_PARSE_REJECTED;
}

/* Process incoming UART byte */

phoenix_parse_status_t phoenix_parser_feed(
    phoenix_parser_t *parser,
    uint8_t byte,
    phoenix_packet_t *packet
)
{
    if (parser == NULL)
    {
        return PHOENIX_PARSE_REJECTED;
    }

    if (packet == NULL)
    {
        return reject(
            parser,
            PHOENIX_ERR_ARGUMENT
        );
    }

    switch (parser->state)
    {
        /* STATE 1: Wait for first SOF */

        case PHOENIX_WAIT_SOF1:

            if (byte == PHOENIX_SOF1)
            {
                parser->buffer[0] = byte;

                parser->used = 1;

                parser->state =
                    PHOENIX_WAIT_SOF2;
            }

            break;

        /* STATE 2: Wait for second SOF */

        case PHOENIX_WAIT_SOF2:

            if (byte == PHOENIX_SOF2)
            {
                parser->buffer[1] = byte;

                parser->used = 2;

                parser->state =
                    PHOENIX_READ_HEADER;
            }
            else if (byte != PHOENIX_SOF1)
            {
                phoenix_parser_reset(parser);
            }

            break;

        /* STATE 3: Receive remaining header */

        case PHOENIX_READ_HEADER:

            parser->buffer[parser->used++] =
                byte;

            if (parser->used == 8)
            {
                /* Validate protocol version */

                if (parser->buffer[2] !=
                    PHOENIX_VERSION)
                {
                    return reject(
                        parser,
                        PHOENIX_ERR_VERSION
                    );
                }

                /* Validate payload length */

                if (parser->buffer[7] >
                    PHOENIX_MAX_PAYLOAD)
                {
                    return reject(
                        parser,
                        PHOENIX_ERR_LENGTH
                    );
                }

                /* Calculate total frame size */

                parser->expected =
                    PHOENIX_MIN_FRAME +
                    parser->buffer[7];

                parser->state =
                    PHOENIX_READ_BODY;
            }

            break;

        /* STATE 4: Receive payload and CRC */

        case PHOENIX_READ_BODY:

            parser->buffer[parser->used++] =
                byte;

            if (parser->used == parser->expected)
            {
                phoenix_result_t result =
                    phoenix_decode(
                        parser->buffer,
                        parser->used,
                        packet
                    );

                if (result != PHOENIX_OK)
                {
                    return reject(
                        parser,
                        result
                    );
                }

                phoenix_parser_reset(parser);

                return PHOENIX_PARSE_FRAME;
            }

            break;

        /* Handle invalid parser state */

        default:

            return reject(
                parser,
                PHOENIX_ERR_ARGUMENT
            );
    }

    return PHOENIX_PARSE_MORE;
}
