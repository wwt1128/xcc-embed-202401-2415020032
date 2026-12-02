/*
 * app.c - PWM 调光 / 按键控制呼吸灯的应用逻辑
 *
 * 本版本按已验证可运行的 ex4 工程逻辑对齐：
 *   EXTI0 回调  : 只置 PE0 下降沿候选事件标志
 *   TIM6 回调   : 只累加 1 ms 应用节拍
 *   主循环      : 以 1 ms 为节拍处理按键消抖、模式切换、CCR1 更新
 *   TIM10 硬件  : 按 TIM10_CH1 / PF6 持续输出 10 kHz PWM
 *
 * 与上一版相比：
 *   1) 按键消抖改为 1 ms 计数式（与 ex4 一致），不再依赖 now-s_key_tick；
 *   2) 灯效更新改为简单 if 判断，去掉可能下溢的 while 循环；
 *   3) 主循环只在毫秒节拍变化时处理一次，避免高频空转。
 */
#include "app.h"

/* ---------------- 可复现的参数 ---------------- */
#if (BREATH_SPEED_SELECT == 0)
#define BREATH_STEP         4u    /* 基础 2 s 版本 */
#else
#define BREATH_STEP         2u    /* 改速 4 s 版本 */
#endif

#define PWM_CCR_MAX         800u  /* = ARR + 1，低电平有效占空比 100% */
#define BREATH_INTERVAL_MS  5u
#define BLINK_INTERVAL_MS   500u
#define KEY_DEBOUNCE_MS     20u
#define AUTO_DEMO_INTERVAL_MS 5000u

/*
 * 任务1固定占空比测试：设为 0/200/400/800 时冻结灯效；
 * 设为 0xFFFFu（默认）时运行综合程序。
 */
#ifndef FIXED_CCR_TEST
#define FIXED_CCR_TEST      0xFFFFu
#endif

/* ---------------- 中断与主循环共享状态 ---------------- */
static volatile uint32_t s_ms = 0u;
static volatile uint8_t  s_key_event = 0u;

/* ---------------- 主循环私有状态 ---------------- */
static uint32_t  s_last_ms = 0u;
static uint32_t  s_effect_tick = 0u;
static uint8_t   s_mode = 0u;          /* 0=常亮 1=闪烁 2=呼吸 */
static uint16_t  s_ccr = PWM_CCR_MAX;
static int8_t    s_dir = 1;
static uint8_t   s_blink_high = 0u;
static uint8_t   s_key_state = 0u;     /* 0=空闲 1=按下消抖 2=已按下 3=释放消抖 */
static uint16_t  s_key_cnt = 0u;
#if (AUTO_DEMO == 1)
static uint32_t  s_auto_tick = 0u;
#endif

/* ---------------- 供中断回调调用 ---------------- */
void APP_TIM6_Tick(void)
{
    s_ms++;
}

void APP_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == KEY_Pin) {
        s_key_event = 1u;
    }
}

/* 只通过 CCR1 改变亮度 */
static void APP_WriteCCR(uint16_t ccr)
{
    s_ccr = ccr;
    __HAL_TIM_SET_COMPARE(&htim10, TIM_CHANNEL_1, s_ccr);
}

/* 切换模式时重置亮度、方向和计时基准（与 ex4 的 ResetEffect 一致） */
static void APP_ResetEffect(void)
{
    s_effect_tick = s_ms;
    s_blink_high = 0u;
#if (AUTO_DEMO == 1)
    s_auto_tick = s_ms;
#endif

    if (s_mode == 0u) {
        APP_WriteCCR(PWM_CCR_MAX);
    } else if (s_mode == 1u) {
        APP_WriteCCR(0u);
    } else {
        s_dir = 1;
        APP_WriteCCR(0u);
    }
}

static void APP_SetMode(uint8_t mode)
{
    s_mode = mode;
    APP_ResetEffect();
}

uint8_t APP_GetMode(void)
{
    return s_mode;
}

/* 取走并清零候选事件（短临界区） */
static uint8_t APP_TakeEvent(void)
{
    uint8_t ev;
    __disable_irq();
    ev = s_key_event;
    s_key_event = 0u;
    __enable_irq();
    return ev;
}

/* ---------------- 初始化 ---------------- */
void APP_Init(void)
{
    s_last_ms = s_ms;

#if (FIXED_CCR_TEST != 0xFFFFu)
    APP_WriteCCR((uint16_t)FIXED_CCR_TEST);
#else
    APP_SetMode(0u);                   /* 上电默认常亮 */
#endif
}

/* ---------------- 主循环轮询处理 ---------------- */
void APP_Process(void)
{
    uint32_t now;
    uint8_t  pin_low;
    uint8_t  key_evt;

    /* 只在 TIM6 的 1 ms 节拍变化时处理一次，和 ex4 的主循环一致 */
    if (s_ms == s_last_ms) {
        return;
    }
    s_last_ms = s_ms;
    now = s_ms;

    key_evt = APP_TakeEvent();
    pin_low = (HAL_GPIO_ReadPin(KEY_GPIO_Port, KEY_Pin) == GPIO_PIN_RESET) ? 1u : 0u;

    /* 1 ms 节拍下的按键消抖：连续 20 次低确认按下，连续 20 次高确认释放 */
    switch (s_key_state) {
    case 0u:                           /* 空闲 */
        if (key_evt) {
            s_key_cnt = 0u;
            s_key_state = 1u;
        }
        break;

    case 1u:                           /* 按下消抖 */
        if (pin_low) {
            if (++s_key_cnt >= KEY_DEBOUNCE_MS) {
#if (FIXED_CCR_TEST == 0xFFFFu)
                APP_SetMode((uint8_t)((s_mode + 1u) % 3u));
#endif
                s_key_cnt = 0u;
                s_key_state = 2u;
            }
        } else {
            s_key_cnt = 0u;
            s_key_state = 0u;
        }
        break;

    case 2u:                           /* 已按下 */
        if (!pin_low) {
            s_key_cnt = 0u;
            s_key_state = 3u;
        }
        break;

    case 3u:                           /* 释放消抖 */
        if (!pin_low) {
            if (++s_key_cnt >= KEY_DEBOUNCE_MS) {
                s_key_cnt = 0u;
                s_key_state = 0u;
            }
        } else {
            s_key_cnt = 0u;
            s_key_state = 2u;
        }
        break;

    default:
        s_key_state = 0u;
        break;
    }

#if (FIXED_CCR_TEST != 0xFFFFu)
    return;                            /* 固定占空比测试：冻结灯效 */
#endif

#if (AUTO_DEMO == 1)
    /* 免按键自动演示：每 5 s 切一次，仅用于排错；报告请用默认 0 */
    if ((uint32_t)(now - s_auto_tick) >= AUTO_DEMO_INTERVAL_MS) {
        APP_SetMode((uint8_t)((s_mode + 1u) % 3u));
        return;
    }
#endif

    switch (s_mode) {
    case 0u:                           /* 常亮：CCR1 保持 800 */
        break;

    case 1u:                           /* 闪烁：500 ms 翻转 */
        if ((uint32_t)(now - s_effect_tick) >= BLINK_INTERVAL_MS) {
            s_effect_tick = now;
            s_blink_high = !s_blink_high;
            APP_WriteCCR(s_blink_high ? PWM_CCR_MAX : 0u);
        }
        break;

    case 2u:                           /* 呼吸：每 5 ms ±BREATH_STEP */
        if ((uint32_t)(now - s_effect_tick) >= BREATH_INTERVAL_MS) {
            s_effect_tick = now;
            if (s_dir > 0) {
                if ((uint16_t)(s_ccr + BREATH_STEP) >= PWM_CCR_MAX) {
                    APP_WriteCCR(PWM_CCR_MAX);
                    s_dir = -1;
                } else {
                    APP_WriteCCR((uint16_t)(s_ccr + BREATH_STEP));
                }
            } else {
                if (s_ccr <= BREATH_STEP) {
                    APP_WriteCCR(0u);
                    s_dir = 1;
                } else {
                    APP_WriteCCR((uint16_t)(s_ccr - BREATH_STEP));
                }
            }
        }
        break;

    default:
        break;
    }
}
