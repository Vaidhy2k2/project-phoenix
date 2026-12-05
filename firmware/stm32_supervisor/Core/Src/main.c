/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

#include <stdio.h>
#include <string.h>

#include "phoenix_protocol.h"
#include "phoenix_parser.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

#define PHOENIX_RESPONSE_TIMEOUT_MS  500U
#define PHOENIX_PING_INTERVAL_MS     2000U
#define PHOENIX_MAX_RETRIES          2U

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/

/* USER CODE BEGIN 0 */

/* Debug logging through USART2 */

static void phoenix_log(const char *message)
{
    HAL_UART_Transmit(
        &huart2,
        (uint8_t *)message,
        strlen(message),
        100
    );
}

/* Send binary packet through USART1 */

static HAL_StatusTypeDef supervisor_send(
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
        return HAL_ERROR;
    }
    return HAL_UART_Transmit(
        &huart1,
        frame,
        (uint16_t)length,
        100
    );
}

/* Receive and validate matching PONG */

static uint8_t supervisor_wait_pong(
    uint8_t expected_sequence,
    uint32_t start_time
)
{
    phoenix_parser_t parser;
    phoenix_packet_t response = {0};

    phoenix_parser_reset(&parser);

    while ((HAL_GetTick() - start_time) <
           PHOENIX_RESPONSE_TIMEOUT_MS)
    {
        uint8_t byte;

        HAL_StatusTypeDef result =
            HAL_UART_Receive(
                &huart1,
                &byte,
                1,
                20
            );

        if (result == HAL_TIMEOUT)
        {
            /* Discard incomplete frame */

            if (parser.used > 0)
            {
                phoenix_parser_reset(&parser);
            }

            continue;
        }

        if (result != HAL_OK)
        {
            return 0;
        }

        phoenix_parse_status_t status =
            phoenix_parser_feed(
                &parser,
                byte,
                &response
            );

        if (status == PHOENIX_PARSE_FRAME)
        {
            /* Validate response fields */

            if (response.source ==
                    PHOENIX_ESP32 &&

                response.destination ==
                    PHOENIX_STM32 &&

                response.command ==
                    PHOENIX_CMD_PONG &&

                response.sequence ==
                    expected_sequence &&

                response.length == 0)
            {
                return 1;
            }
        }
    }

    return 0;
}

/* Send PING with bounded retransmission */

static uint8_t supervisor_ping(
    uint8_t sequence
)
{
    char log_buffer[128];

    phoenix_packet_t request = {
        .source = PHOENIX_STM32,
        .destination = PHOENIX_ESP32,
        .command = PHOENIX_CMD_PING,
        .sequence = sequence,
        .length = 0
    };

    for (uint8_t attempt = 0;
         attempt <= PHOENIX_MAX_RETRIES;
         attempt++)
    {
        snprintf(
            log_buffer,
            sizeof(log_buffer),
            "[TX] PING | SEQ=%u | ATTEMPT=%u\r\n",
            (unsigned)sequence,
            (unsigned)(attempt + 1)
        );

        phoenix_log(log_buffer);

        /* Clear stale UART data/error flags */

        __HAL_UART_CLEAR_OREFLAG(&huart1);

        uint32_t start_time = HAL_GetTick();

        if (supervisor_send(&request) == HAL_OK)
        {
            if (supervisor_wait_pong(
                    sequence, start_time))
            {
                uint32_t rtt =
                    HAL_GetTick() - start_time;

                snprintf(
                    log_buffer,
                    sizeof(log_buffer),
                    "[RX] PONG | SEQ=%u | RTT=%lu ms\r\n",
                    (unsigned)sequence,
                    (unsigned long)rtt
                );

                phoenix_log(log_buffer);

                phoenix_log(
                    "[OK] CRC and sequence validated\r\n"
                );

                return 1;
            }

            phoenix_log(
                "[WARN] Response timeout or invalid frame\r\n"
            );
        }
        else
        {
            phoenix_log(
                "[ERROR] Transmission failed\r\n"
            );
        }

        if (attempt < PHOENIX_MAX_RETRIES)
        {
            phoenix_log("[RETRY] Retrying PING\r\n");

            HAL_Delay(100);
        }
    }

    return 0;
}

/* USER CODE END 0 */


/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();

  /* USER CODE BEGIN 2 */

  uint8_t sequence = 1;

  phoenix_log(
      "\r\n==============================\r\n"
      "PROJECT PHOENIX v0.2\r\n"
      "STM32 Binary Supervisor\r\n"
      "[OK] Binary protocol initialized\r\n"
      "==============================\r\n"
  );

  /* USER CODE END 2 */



  /* Infinite loop */
  /* USER CODE BEGIN WHILE */

  while (1)
  {
      /* USER CODE END WHILE */

      /* USER CODE BEGIN 3 */

      if (supervisor_ping(sequence))
      {
          phoenix_log(
              "[OK] ESP32 worker online\r\n"
          );

          HAL_GPIO_WritePin(
              GPIOA,
              GPIO_PIN_5,
              GPIO_PIN_SET
          );
      }
      else
      {
          phoenix_log(
              "[ERROR] ESP32 worker offline\r\n"
          );

          HAL_GPIO_WritePin(
              GPIOA,
              GPIO_PIN_5,
              GPIO_PIN_RESET
          );
      }

      sequence++;

      phoenix_log(
          "------------------------------\r\n"
      );

      HAL_Delay(PHOENIX_PING_INTERVAL_MS);
  }

  /* USER CODE END 3 */
  }


/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
