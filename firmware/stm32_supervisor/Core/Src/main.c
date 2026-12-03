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

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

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

static void phoenix_log(const char *message)
{
    HAL_UART_Transmit(
        &huart2,
        (uint8_t *)message,
        strlen(message),
        100
    );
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

  uint8_t boot_msg[] =
      "\r\nPROJECT PHOENIX v0.1\r\n"
      "STM32 Supervisor Node\r\n"
      "[OK] System initialized\r\n";

  HAL_UART_Transmit(
      &huart2,
      boot_msg,
      sizeof(boot_msg) - 1,
      HAL_MAX_DELAY
  );

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */

	  uint8_t ping[] = "PING\n";

	  char response[32] = {0};
	  char log_buffer[128];

	  uint8_t byte;
	  uint16_t index = 0;
	  uint8_t complete = 0;

	  phoenix_log("[TX] PING\r\n");

	  // Record transmission start time
	  uint32_t start_time = HAL_GetTick();

	  // Send PING to ESP32 through USART1
	  HAL_StatusTypeDef tx_status = HAL_UART_Transmit(
	      &huart1,
	      ping,
	      sizeof(ping) - 1,
	      100
	  );

	  // Wait for ESP32 response
	  if (tx_status == HAL_OK)
	  {
	      while ((HAL_GetTick() - start_time) < 500)
	      {
	          HAL_StatusTypeDef rx_status = HAL_UART_Receive(
	              &huart1,
	              &byte,
	              1,
	              20
	          );

	          if (rx_status == HAL_TIMEOUT)
	          {
	              continue;
	          }

	          if (rx_status != HAL_OK)
	          {
	              break;
	          }

	          if (byte == '\r')
	          {
	              continue;
	          }

	          if (byte == '\n')
	          {
	              complete = 1;
	              break;
	          }

	          if (index >= sizeof(response) - 1)
	          {
	              break;
	          }

	          response[index++] = (char)byte;
	      }
	  }

	  // Terminate the received string
	  response[index] = '\0';

	  // Calculate round-trip time
	  uint32_t response_time = HAL_GetTick() - start_time;

	  // Verify the received response
	  if (complete && strcmp(response, "PONG") == 0)
	  {
	      snprintf(
	          log_buffer,
	          sizeof(log_buffer),
	          "[RX] PONG | RTT: %lu ms\r\n",
	          (unsigned long)response_time
	      );

	      phoenix_log(log_buffer);
	      phoenix_log("[OK] ESP32 worker online\r\n");

	      HAL_GPIO_WritePin(
	          GPIOA,
	          GPIO_PIN_5,
	          GPIO_PIN_SET
	      );
	  }
	  else
	  {
	      if (complete)
	      {
	          snprintf(
	              log_buffer,
	              sizeof(log_buffer),
	              "[ERROR] Unexpected response: %s\r\n",
	              response
	          );

	          phoenix_log(log_buffer);
	      }
	      else
	      {
	          phoenix_log("[ERROR] No valid response\r\n");
	      }

	      HAL_GPIO_WritePin(
	          GPIOA,
	          GPIO_PIN_5,
	          GPIO_PIN_RESET
	      );
	  }

	  phoenix_log("------------------------------\r\n");

	  HAL_Delay(2000);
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
