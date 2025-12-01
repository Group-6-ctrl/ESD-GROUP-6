/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : PARKING SYSTEM (BUZZER ON FULL SLOT)
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "i2c_lcd.h"
#include <stdio.h>

/* --- CẤU HÌNH --- */
#define SERVO_OPEN  1500
#define SERVO_CLOSE 500

/* --- BIẾN TOÀN CỤC --- */
I2C_HandleTypeDef hi2c1;
TIM_HandleTypeDef htim3;
I2C_LCD_HandleTypeDef lcd1;

char msg_buffer[20];
uint8_t is_pulse_sent = 0;
uint8_t manual_mode = 0;

/* --- NGUYÊN MẪU HÀM --- */
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_TIM3_Init(void);

/* Hàm Servo (PB0) */
void Servo_Write(uint16_t pulse_width) {
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_3, pulse_width);
}

int main(void)
{
  /* KHỞI TẠO */
  HAL_Init();
  SystemClock_Config();
  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_TIM3_Init();

  /* Init LCD */
  lcd1.hi2c = &hi2c1;
  lcd1.address = (0x27 << 1);
  lcd_init(&lcd1);
  lcd_gotoxy(&lcd1, 0, 0);
  lcd_puts(&lcd1, "System Ready!");
  HAL_Delay(1000);
  lcd_clear(&lcd1);

  /* Init Servo */
  HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_3);
  Servo_Write(SERVO_CLOSE);

  int free_slots = 0;

  while (1)
  {
    // 1. ĐẾM SLOT (PA0-2)
    free_slots = 0;
    if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_SET) free_slots++;
    if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_1) == GPIO_PIN_SET) free_slots++;
    if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_2) == GPIO_PIN_SET) free_slots++;

    // 2. NÚT MANUAL (PB5)
    if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_5) == GPIO_PIN_RESET) {
        HAL_Delay(50);
        if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_5) == GPIO_PIN_RESET) {
            manual_mode = !manual_mode;
            lcd_clear(&lcd1);
            HAL_Delay(400);
        }
    }

    // 3. ĐIỀU KHIỂN
    if (manual_mode == 1)
    {
        // *** MANUAL MODE ***
        lcd_gotoxy(&lcd1, 0, 0); lcd_puts(&lcd1, "== MANUAL MODE ==");
        lcd_gotoxy(&lcd1, 0, 1); lcd_puts(&lcd1, "GATE FORCED OPEN ");
        Servo_Write(SERVO_OPEN);

        // Nháy Đỏ (PA6) và Còi (PA4) để cảnh báo
        HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_6);
        HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_4); // <--- CÒI NHÁY

        // Tắt Xanh, Xung
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5|GPIO_PIN_7, GPIO_PIN_RESET);
    }
    else
    {
        // *** AUTO MODE ***
        lcd_gotoxy(&lcd1, 0, 0);
        if (free_slots == 0) lcd_puts(&lcd1, "   FULL SLOT    ");
        else {
            sprintf(msg_buffer, "Slot free: %d    ", free_slots);
            lcd_puts(&lcd1, msg_buffer);
        }

        // A. XE RA (PB1) - Ưu tiên mở cổng
        if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_1) == GPIO_PIN_RESET)
        {
            lcd_gotoxy(&lcd1, 0, 1); lcd_puts(&lcd1, "Vehicle Exiting ");
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);   // Xanh ON
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET); // Đỏ OFF

            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET); // <--- CÒI TẮT
            Servo_Write(SERVO_OPEN);
        }

        // B. XE VÀO (PA3) - Kiểm tra chỗ trống
        else if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_3) == GPIO_PIN_RESET)
        {
            if (free_slots > 0) {
                // --- CÒN CHỖ: ĐƯỢC VÀO ---
                lcd_gotoxy(&lcd1, 0, 1); lcd_puts(&lcd1, "Gate Opening... ");

                HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);   // Xanh ON
                HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET); // Đỏ OFF

                HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET); // <--- CÒI TẮT (Tuyệt đối tắt)
                Servo_Write(SERVO_OPEN);

                if (is_pulse_sent == 0) {
                    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_SET);
                    HAL_Delay(500);
                    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET);
                    is_pulse_sent = 1;
                }
            } else {
                // --- HẾT CHỖ: CẤM VÀO + BÁO ĐỘNG ---
                lcd_gotoxy(&lcd1, 0, 1); lcd_puts(&lcd1, "FULL! NO ENTRY  ");

                HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_SET);   // Đỏ ON
                HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5|GPIO_PIN_7, GPIO_PIN_RESET);

                // ===> BẬT CÒI CẢNH BÁO (PA4) <===
                HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);

                Servo_Write(SERVO_CLOSE); // Giữ cổng đóng
            }
        }

        // C. KHÔNG CÓ XE
        else
        {
            lcd_gotoxy(&lcd1, 0, 1); lcd_puts(&lcd1, "                ");

            // Tắt hết Đèn, Còi
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7, GPIO_PIN_RESET);
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET); // <--- CÒI TẮT

            Servo_Write(SERVO_CLOSE);
            is_pulse_sent = 0;
        }
    }
    HAL_Delay(100);
  }
}

/* --- CẤU HÌNH HỆ THỐNG --- */
void SystemClock_Config(void) {
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  HAL_RCC_OscConfig(&RCC_OscInitStruct);
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK|RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
  HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0);
}

static void MX_TIM3_Init(void) {
  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 7;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 19999;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  HAL_TIM_Base_Init(&htim3);
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  HAL_TIM_ConfigClockSource(&htim3, &sClockSourceConfig);
  HAL_TIM_PWM_Init(&htim3);
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig);
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC, TIM_CHANNEL_3);

  GPIO_InitTypeDef GPIO_InitStruct = {0};
  __HAL_RCC_GPIOB_CLK_ENABLE();
  GPIO_InitStruct.Pin = GPIO_PIN_0;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
}

static void MX_I2C1_Init(void) {
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 100000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  HAL_I2C_Init(&hi2c1);
}

static void MX_GPIO_Init(void) {
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  // Reset Outputs
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4|GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7, GPIO_PIN_RESET);

  // 1. Input Sensors (PA0-PA3) - No Pull
  GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_3;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  // 2. Output LEDs/Buzzer/Signal (PA4-PA7)
  // CHÚ Ý: PA4 đã được cấu hình là Output cho Còi/Đèn cảnh báo
  GPIO_InitStruct.Pin = GPIO_PIN_4|GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  // 3. Input Exit Sensor (PB1) - No Pull
  GPIO_InitStruct.Pin = GPIO_PIN_1;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  // 4. Input Button (PB5) - Pull Up
  GPIO_InitStruct.Pin = GPIO_PIN_5;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
}

void Error_Handler(void) { __disable_irq(); while (1){} }
