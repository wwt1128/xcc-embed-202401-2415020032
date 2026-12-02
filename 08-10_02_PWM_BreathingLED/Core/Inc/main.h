/* USER CODE BEGIN Header */
/**
  * @file           main.h
  * @brief          PWM 调光与按键控制呼吸灯 - STM32F407ZET6 / HAL
  *
  * K1 : PE0, 上拉, 按下低电平 (P8 的 2、3 脚短接接地)
  * L7 : PF6, 低电平点亮, 复用 AF3 = TIM10_CH1
  * TIM6 : 1 ms 应用节拍; TIM10 : 10 kHz PWM
  */
/* USER CODE END Header */
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f4xx_hal.h"

#define KEY_Pin        GPIO_PIN_0
#define KEY_GPIO_Port  GPIOE
#define LED_Pin        GPIO_PIN_6
#define LED_GPIO_Port  GPIOF

extern TIM_HandleTypeDef htim6;
extern TIM_HandleTypeDef htim10;

void Error_Handler(void);
void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);

#ifdef __cplusplus
}
#endif
#endif /* __MAIN_H */
