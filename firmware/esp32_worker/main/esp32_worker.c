
#include <stdio.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/uart.h"
#include "esp_log.h"
#include "esp_err.h"

#include "phoenix_protocol.h"
#include "phoenix_parser.h"

#define WORKER_UART     UART_NUM_2
#define WORKER_TX_PIN   17
#define WORKER_RX_PIN   16
#define WORKER_BAUD     115200
#define UART_BUF_SIZE   1024

static const char *TAG = "PHOENIX_WORKER";

/* Initialize UART2 */

static void worker_uart_init(void)
{
    const uart_config_t config = {
        .baud_rate = WORKER_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT
    };

    ESP_ERROR_CHECK(
        uart_driver_install(
            WORKER_UART,
            UART_BUF_SIZE,
            0,
            0,
            NULL,
            0
        )
    );

    ESP_ERROR_CHECK(
        uart_param_config(
            WORKER_UART,
            &config
        )
    );

    ESP_ERROR_CHECK(
        uart_set_pin(
            WORKER_UART,
            WORKER_TX_PIN,
            WORKER_RX_PIN,
            UART_PIN_NO_CHANGE,
            UART_PIN_NO_CHANGE
        )
    );

    ESP_ERROR_CHECK(
        uart_flush_input(WORKER_UART)
    );
}

/* Encode and transmit a binary packet */

static void worker_send_packet(
    const phoenix_packet_t *packet
)
{
    uint8_t frame[PHOENIX_MAX_FRAME];

    size_t length = phoenix_encode(
        packet,
        frame,
        sizeof(frame)
    );

    if (length == 0)
    {
        ESP_LOGE(TAG, "Encoding failed");
        return;
    }

    int written = uart_write_bytes(
        WORKER_UART,
        frame,
        length
    );

    if (written != (int)length)
    {
        ESP_LOGE(TAG, "UART transmission failed");
        return;
    }

    ESP_LOGI(
        TAG,
        "[TX] CMD=0x%02X SEQ=%u LEN=%u",
        (unsigned)packet->command,
        (unsigned)packet->sequence,
        (unsigned)length
    );
}

/* Process a validated incoming packet */

static void worker_process_packet(
    const phoenix_packet_t *request
)
{
    /* Validate source and destination */

    if (request->destination != PHOENIX_ESP32 ||
        request->source != PHOENIX_STM32)
    {
        ESP_LOGW(TAG, "Invalid device address");
        return;
    }

    ESP_LOGI(
        TAG,
        "[RX] CMD=0x%02X SEQ=%u LEN=%u",
        (unsigned)request->command,
        (unsigned)request->sequence,
        (unsigned)request->length
    );

    /* Respond to PING */

    if (request->command == PHOENIX_CMD_PING &&
        request->length == 0)
    {
        phoenix_packet_t response = {
            .source = PHOENIX_ESP32,
            .destination = request->source,
            .command = PHOENIX_CMD_PONG,
            .sequence = request->sequence,
            .length = 0
        };

        worker_send_packet(&response);
    }
    else
    {
        ESP_LOGW(
            TAG,
            "Unsupported command or payload"
        );
    }
}

/* Application entry point */

void app_main(void)
{
    ESP_LOGI(TAG, "========================");
    ESP_LOGI(TAG, "PROJECT PHOENIX v0.2");
    ESP_LOGI(TAG, "ESP32 Binary Worker");
    ESP_LOGI(TAG, "========================");

    worker_uart_init();

    phoenix_parser_t parser;

    phoenix_packet_t packet = {0};

    phoenix_parser_reset(&parser);

    ESP_LOGI(TAG, "[OK] UART2 initialized");
    ESP_LOGI(TAG, "[OK] Binary protocol ready");
    ESP_LOGI(TAG, "Waiting for supervisor...");

    while (1)
    {
        uint8_t byte;

        int received = uart_read_bytes(
            WORKER_UART,
            &byte,
            1,
            pdMS_TO_TICKS(100)
        );

        /* Handle incomplete frame timeout */

        if (received == 0)
        {
            if (parser.used > 0)
            {
                phoenix_parser_reset(&parser);

                ESP_LOGW(
                    TAG,
                    "Partial frame timeout"
                );
            }

            continue;
        }

        /* Handle UART driver error */

        if (received < 0)
        {
            phoenix_parser_reset(&parser);

            ESP_LOGE(TAG, "UART read failed");

            vTaskDelay(pdMS_TO_TICKS(10));

            continue;
        }

        /* Feed byte into FSM */

        phoenix_parse_status_t status =
            phoenix_parser_feed(
                &parser,
                byte,
                &packet
            );

        /* Process complete frame */

        if (status == PHOENIX_PARSE_FRAME)
        {
            worker_process_packet(&packet);
        }

        /* Handle invalid frame */

        else if (status == PHOENIX_PARSE_REJECTED)
        {
            ESP_LOGW(
                TAG,
                "[REJECTED] Error=%d",
                (int)parser.last_error
            );
        }
    }
}
