#ifndef __APP_H
#define __APP_H

#include "main.h"

/*
 * 呼吸速度参数切换（任务4）
 *   0 = 基础版：完整呼吸周期约 2 s，步长 4 / 间隔 5 ms
 *   1 = 改速版：完整呼吸周期约 4 s，步长 2 / 间隔 5 ms
 * 两种设置均保持 TIM10 PWM 10 kHz、CCR1 范围 0..800、TIM6 的 1 ms 节拍不变。
 */
#ifndef BREATH_SPEED_SELECT
#define BREATH_SPEED_SELECT 0
#endif

/*
 * 免按键自动演示开关（用于快速验证板子/PWM 是否正常）
 *   0 = 实验要求行为：上电常亮，必须短按 K1 才切换（默认）
 *   1 = 上电后每 5 s 自动切换 常亮->闪烁->呼吸->常亮；K1 仍可随时手动切换
 * 注意：提交实验报告请用默认 0；自动演示只用于排错和预览。
 */
#ifndef AUTO_DEMO
#define AUTO_DEMO 0
#endif

void APP_Init(void);
void APP_Process(void);
void APP_TIM6_Tick(void);
void APP_EXTI_Callback(uint16_t GPIO_Pin);
uint8_t APP_GetMode(void);

#endif /* __APP_H */
