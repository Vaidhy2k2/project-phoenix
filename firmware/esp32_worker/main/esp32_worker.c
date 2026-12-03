
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_err.h"

#define PHOENIX_UART       UART_NUM_2
#define PHOENIX_TX_PIN     17
#define PHOENIX_RX_PIN     16
#define PHOENIX_BAUD_RATE  115200

#define RX_BUFFER_SIZE     1024
#define CMD_BUFFER_SIZE    64

static const char *TAG = "PHOENIX";

static void phoenix_uart_init(void)
{
    const uart_config_t config = {
        .baud_rate = PHOENIX_BAUD_RATE,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT
    };

    ESP_ERROR_CHECK(uart_driver_install(
        PHOENIX_UART,
        RX_BUFFER_SIZE,
        0, 0, NULL, 0
    ));

    ESP_ERROR_CHECK(uart_param_config(
        PHOENIX_UART, &config
    ));

    ESP_ERROR_CHECK(uart_set_pin(
        PHOENIX_UART,
        PHOENIX_TX_PIN,
        PHOENIX_RX_PIN,
        UART_PIN_NO_CHANGE,
        UART_PIN_NO_CHANGE
    ));

    ESP_LOGI(TAG, "UART2 initialized");
}

static void send_response(const char *response)
{
    int sent = uart_write_bytes(
        PHOENIX_UART,
        response,
        strlen(response)
    );

    ESP_LOGI(TAG, "TX: %s (%d bytes)",
             response, sent);
}

static const char *get_response(const char *cmd)
{
    if (strcmp(cmd, "PING") == 0)
        return "PONG\n";

    if (strcmp(cmd, "STATUS") == 0)
        return "READY\n";

    if (strcmp(cmd, "HELLO") == 0)
        return "PHOENIX_ESP32\n";

    return "ERROR\n";
}

static void process_command(const char *cmd)
{
    ESP_LOGI(TAG, "RX: %s", cmd);

    send_response(get_response(cmd));
}

void app_main(void)
{
    ESP_LOGI(TAG, "PROJECT PHOENIX v0.1");
    ESP_LOGI(TAG, "ESP32 Primary Worker Node");

    phoenix_uart_init();

    char command[CMD_BUFFER_SIZE];
    size_t index = 0;
    uint8_t byte;
    bool discard = false;

    ESP_LOGI(TAG, "Worker ready");
    ESP_LOGI(TAG, "Waiting for supervisor commands");

    while (1)
    {
        int received = uart_read_bytes(
            PHOENIX_UART,
            &byte,
            1,
            pdMS_TO_TICKS(100)
        );

        if (received <= 0)
            continue;

        if (byte == '\r')
            continue;

        if (byte == '\n')
        {
            if (discard)
            {
                send_response("ERROR\n");
            }
            else if (index > 0)
            {
                command[index] = '\0';
                process_command(command);
            }

            index = 0;
            discard = false;
        }
        else if (!discard)
        {
            if (byte >= 32 && byte <= 126 &&
                index < CMD_BUFFER_SIZE - 1)
            {
                command[index++] = (char)byte;
            }
            else
            {
                index = 0;
                discard = true;

                ESP_LOGW(TAG, "Invalid command");
            }
        }
    }
}
