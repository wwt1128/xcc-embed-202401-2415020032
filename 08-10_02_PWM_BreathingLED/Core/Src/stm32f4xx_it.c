/*
 * stm32f4xx_it.c - 中断入口与唯一的 HAL 回调
 *
 * SysTick : HAL 默认时基（HAL_GetTick），不与 TIM6 应用节拍混用
 * TIM6    : 1 ms 应用节拍 -> APP_TIM6_Tick()
 * EXTI0   : PE0 下降沿 -> HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_0)
 *           -> HAL_GPIO_EXTI_Callback() -> APP_EXTI_Callback()
 * 回调内只置标志，不做消抖、不运行灯效。
 */
#include "main.h"
#include "stm32f4xx_it.h"
#include "app.h"

void NMI_Handler(void) { while (1) {} }
void HardFault_Handler(void) { while (1) {} }
void MemManage_Handler(void) { while (1) {} }
void BusFault_Handler(void) { while (1) {} }
void UsageFault_Handler(void) { while (1) {} }
void SVC_Handler(void) {}
void DebugMon_Handler(void) {}
void PendSV_Handler(void) {}

void SysTick_Handler(void)
{
    HAL_IncTick();
}

void TIM6_DAC_IRQHandler(void)
{
    HAL_TIM_IRQHandler(&htim6);
}

void EXTI0_IRQHandler(void)
{
    HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_0);
}

/* 全工程只保留这一份同名 HAL 回调 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM6) {
        APP_TIM6_Tick();
    }
}

/* 全工程只保留这一份同名 HAL 回调 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    APP_EXTI_Callback(GPIO_Pin);
}
