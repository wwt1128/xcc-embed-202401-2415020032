# 实验3 PWM调光与按键控制呼吸灯

工程名称：`08-10-02_PWM_BreathingLED`　芯片：STM32F407ZET6　工具：STM32CubeMX 6.13 + Keil MDK 5（ARMCC/ARMCLANG 均可）

本目录是**已经编译通过、可直接下载到板子**的完整工程：

- Keil 工程：`MDK-ARM/08-10-02_PWM_BreathingLED.uvprojx`
- 已生成的固件：`MDK-ARM/08-10-02_PWM_BreathingLED/08-10-02_PWM_BreathingLED.hex`（另有 `.axf`，`build/firmware.hex` 为 AC6 编译的等价固件）
- 免按键自动演示固件：`build_auto/firmware_auto.hex`（仅用于排错/预览，上电每 5 s 自动切换三种灯效）
- CubeMX 配置：`08-10-02_PWM_BreathingLED.ioc`
- 应用逻辑：`Core/Src/app.c`、`Core/Inc/app.h`
- 编译日志：`uv4_build.log`（Keil 命令行实测：0 Error，0 Warning）

> 注意：工程已经配好，**不要点击 CubeMX 的 Generate Code 覆盖 `Core/Src`**，否则 `app.c/app.h` 中的业务逻辑需要重新接入。`.ioc` 用于核对配置和提交实验记录。

---

## 一、硬件连接与下载

| 项目 | 本工程设置 |
| --- | --- |
| 按键 K1 | PE0，内部上拉，按下为低电平；**P8 的 2、3 脚短接**（使 K1 所在行接地），不要同时接通 1 脚 |
| LED L7 | PF6，低电平点亮；配置为 AF3 = TIM10_CH1，由 PWM 驱动，不再用 GPIO 翻转 |
| 调试接口 | 板载 CMSIS-DAP，SWD（SWDIO=PA13，SWCLK=PA14），USB 线接 CMSIS-DAP 对应 USB 口 |
| 时钟 | HSE 8 MHz → PLL 168 MHz；APB1 42 MHz（TIM6 输入 84 MHz），APB2 84 MHz（TIM10 输入 168 MHz） |

下载方法：用 Keil 打开 `.uvprojx`，确认 Target 为 STM32F407ZETx、Debug 选择 CMSIS-DAP、SWD，点击 Build（F7）后再 Download（F8）；也可直接用现成 hex 通过 STM32CubeProgrammer / 其他下载工具烧录。下载后复位，默认进入**常亮**。

> **“现在只有常亮，没有闪烁和呼吸”怎么办？**
> 1. 常亮是实验要求的**上电默认状态**，不会自动进入闪烁/呼吸。必须**短按并释放 K1**，每按一次才切换一次：常亮 → 闪烁 → 呼吸 → 常亮。
> 2. 检查跳线：P8 **只短接 2、3 脚**（让 K1 所在行接地），**不要接通 1 脚**（1 脚接 PE4，是本实验不用的矩阵行）。
> 3. 快速定位：先烧录 `build_auto/firmware_auto.hex`。它不需要按键，上电后自动每 5 s 循环三种灯效，K1 仍可手动切换。
>    - 自动版能看到闪烁/呼吸 → 板子、PWM、下载都正常，问题只在 K1/PE0 或 P8 跳线；回到实验版检查按键与跳线。
>    - 自动版也只有常亮 → 检查是否下载成功、是否复位、板子供电/LED 是否正常。
> 4. 提交实验报告时请烧回 `MDK-ARM/.../08-10-02_PWM_BreathingLED.hex`（默认 `AUTO_DEMO=0`），自动演示版只用于排错和预览。

---

## 二、CubeMX 配置（与代码一致）

| 外设 | 配置 |
| --- | --- |
| RCC | HSE ON；PLL M=8, N=336, P=2, Q=4；SYSCLK=168 MHz；AHB=/1，APB1=/4，APB2=/2 |
| SYS | Debug = Serial Wire（PA13/PA14） |
| TIM6 | Internal Clock；向上计数；PSC=83，ARR=999；AutoReloadPreload=Enable；**开更新中断**；HAL 时基仍用 SysTick |
| TIM10 | Internal Clock；向上计数；PSC=20，ARR=799；PWM Mode 1，CH1 Pulse=800，**CH Polarity = Low**，AutoReloadPreload=Enable；PF6 = TIM10_CH1 (AF3)；不开 TIM10 中断 |
| EXTI0 | PE0，GPIO_MODE_IT_FALLING（下降沿），GPIO_PULLUP；NVIC 使能 EXTI0_IRQn |
| NVIC | TIM6_DAC_IRQn 优先级 1；EXTI0_IRQn 优先级 0；SysTick 保持 HAL 默认 |

核对位置：CubeMX 的 **Clock Configuration** 页（APB1 Timer clocks = 84 MHz，APB2 Timer clocks = 168 MHz），以及 **Pinout & Configuration → Timers → TIM6/TIM10 → Parameter Settings**。

---

## 三、必须完成的计算（代入过程与单位）

**1）TIM6 应用节拍**

```
f_TIM6 = 84 MHz                  （APB1=42 MHz，预分频非 1，定时器时钟 ×2）
T_TIM6 = (PSC + 1) × (ARR + 1) / f_TIM6
       = (83 + 1) × (999 + 1) / 84,000,000
       = 84,000 / 84,000,000 s
       = 0.001 s = 1 ms           → 1 kHz 应用节拍
```

**2）PWM 频率与周期**

```
f_TIM10 = 168 MHz                （APB2=84 MHz，预分频非 1，定时器时钟 ×2）
f_PWM   = f_TIM10 / [(PSC + 1) × (ARR + 1)]
        = 168,000,000 / [(20 + 1) × (799 + 1)]
        = 168,000,000 / 16,800 = 10,000 Hz = 10 kHz
T_PWM   = 1 / 10,000 = 0.0001 s = 100 μs
```

**3）有效占空比（向上计数 + PWM Mode 1 + Low 极性）**

Low 极性且 PWM Mode 1 时，CNT < CCR1 期间输出低电平，LED 低有效，故：

```
有效低电平占空比 = CCR1 / (ARR + 1) = CCR1 / 800
```

| CCR1 | 有效低电平占空比 | 仪器测得的高电平占空比 | 预期现象 |
| --- | --- | --- | --- |
| 0 | 0 / 800 = 0% | 100% | 熄灭（PF6 恒定高） |
| 200 | 200 / 800 = 25% | 75% | 微亮 |
| 400 | 400 / 800 = 50% | 50% | 中等亮度 |
| 800 | 800 / 800 = 100% | 0% | 持续点亮（PF6 恒定低） |

0% 和 100% 时输出为恒定电平，示波器/逻辑仪不显示有效频率，只显示恒定高/低，属正常现象。

**4）闪烁周期**

每 500 ms 在 CCR1=0 与 800 之间切换，完整亮灭周期 = 2 × 500 ms = 1000 ms ≈ 1 s。

**5）基础呼吸周期（2 s）**

```
每 5 ms 更新一次 CCR1，每次 ±4
0 → 800：800 / 4 = 200 次 × 5 ms = 1000 ms
800 → 0：200 次 × 5 ms = 1000 ms
完整周期 = 2000 ms = 2 s
```

**6）改速验证（4 s，任务4）**

保持 f_PWM=10 kHz、CCR1 范围 0~800、TIM6 的 1 ms 节拍不变，只把步长改为 ±2（间隔仍 5 ms）：

```
0 → 800：800 / 2 = 400 次 × 5 ms = 2000 ms
800 → 0：400 次 × 5 ms = 2000 ms
完整周期 = 4000 ms = 4 s
```

变亮方向（0→800）与变暗方向（800→0）对称，均在端点处分方向翻转。代码中用 `app.h` 的 `BREATH_SPEED_SELECT` 切换：0 = 基础 2 s，1 = 改速 4 s。

---

## 四、程序结构与运行逻辑

| 部分 | 职责（对应代码） |
| --- | --- |
| EXTI0 中断及用户回调 | `EXTI0_IRQHandler` → `HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_0)` → 唯一的 `HAL_GPIO_EXTI_Callback` → `APP_EXTI_Callback()`，**只把 s_key_event 置 1**，不消抖、不改灯效 |
| TIM6 周期回调 | `TIM6_DAC_IRQHandler` → `HAL_TIM_IRQHandler` → 唯一的 `HAL_TIM_PeriodElapsedCallback` → `APP_TIM6_Tick()`，**只累加 1 ms 计数 s_ms** |
| 主循环 | `APP_Process()`：仅在 TIM6 的 1 ms 节拍变化时处理一次；短临界区取走并清零事件标志；以 1 ms 计数方式做 20 ms 低/高消抖并切换模式；用简单 `if` 更新时间条件并改写 CCR1 |
| TIM10 硬件 | `HAL_TIM_PWM_Start()` 后持续输出 PWM；软件只通过 `__HAL_TIM_SET_COMPARE()` 改 CCR1，不再操作 PF6 的 GPIO 输出 |

补充要点：

- 模式切换顺序：`常亮(0) → 闪烁(1) → 呼吸(2) → 常亮(0)`；上电默认常亮。
- 切换模式时统一重置亮度、方向与计时基准：常亮从 CCR1=800 开始，闪烁和呼吸从 CCR1=0 开始，呼吸方向为“变亮”。
- 长按只切一次：确认按下后立即切换一次，之后状态保持“已按下”，必须检测到连续 20 ms 高电平才回到“可再次按下”。
- 回调与主循环共享的 `s_ms`、`s_key_event` 是 `volatile` 标量；取走并清零 `s_key_event` 用 `__disable_irq()/__enable_irq()` 短临界区，避免读写交错丢失候选事件；单个标志只表示“有候选事件”，不记录事件次数。
- 主循环没有 `HAL_Delay()` 或长阻塞，闪烁/呼吸期间按键仍能及时响应。
- 应用逻辑已按本机已验证可运行的 `D:\QY\ex4` 工程对齐：主循环以 1 ms 为节拍、按键用 1 ms 计数消抖、灯效用简单 `if` 判断；初始化也按同样顺序（先设置默认 CCR1，再启动 TIM6/TIM10），PF6 速度设为 HIGH，TIM10 初始 Pulse=0，TIM6 中断优先级 0。这消除了上一版依赖时间差累计和 `while` 循环可能卡在常亮的风险。
- 若仍需按 K1 切换，请用 `MDK-ARM/.../08-10-02_PWM_BreathingLED.hex`（默认 `AUTO_DEMO=0`）；若只想先看效果，用 `build_auto/firmware_auto.hex`（`AUTO_DEMO=1`，每 5 s 自动循环，K1 仍可手动切换）。

### 任务1：固定占空比调光的临时改法

在 `Core/Src/app.c` 顶部把：

```c
#define FIXED_CCR_TEST      0xFFFFu
```

依次改为 `0u`、`200u`、`400u`、`800u`，重新编译下载，即可观察熄灭、微亮、中等亮度、持续点亮；此时灯效更新被冻结，数值不会被呼吸/闪烁逻辑覆盖。测试完成后恢复为 `0xFFFFu` 并重新下载，恢复综合程序。

### 任务4：2 s / 4 s 呼吸切换

在 `Core/Inc/app.h` 中把 `BREATH_SPEED_SELECT` 由 `0` 改为 `1`，重新编译下载即可得到约 4 s 的完整呼吸周期；改回 `0` 恢复 2 s。两种设置下 PWM 参数和 TIM6 节拍都不变。

---

## 五、测试与记录（预测/预期已给出，实测栏请按实际观察填写）

> 没有仪器时，“实测结果”写“按配置计算”或“视频观察（统计 N 个周期取平均）”，不要把理论值写成仪器实测值。周期观察建议用手机录制多个完整周期再取平均。

| 测试项目 | 预测/预期 | 实测结果（待填） |
| --- | --- | --- |
| 上电运行 | 默认常亮，PF6 恒定低，L7 持续点亮；程序正常启动 |  |
| 固定占空比 CCR1=0/200/400/800 | 熄灭/微亮/中等/持续亮，亮度依次递增 |  |
| 模式循环 | 短按并释放：常亮→闪烁→呼吸→常亮，至少连续两轮 |  |
| 长按测试 | 按住约 2 s 仅切换一次；稳定释放后可再次切换 |  |
| 闪烁周期 | 500 ms 翻转一次，完整亮灭周期约 1 s |  |
| 基础呼吸 | 变亮、变暗均正常，完整周期约 2 s |  |
| 改速验证 | PWM 仍 10 kHz，完整呼吸周期约 4 s，两个方向均正常 |  |
| 运行响应 | 呼吸、闪烁期间均可按键切换，不必等待整段灯效结束 |  |
| 仪器测量（选做） | CCR1=200/400 时高电平占空比约 75%/50%，周期约 100 μs；0%/100% 为恒定电平 |  |

排错提示：先用断点确认“中断置标志、主循环轮询处理”的时序，确认后清除断点连续运行；长阻塞会同时影响按键采样与灯效更新，即使 TIM6 仍在中断，也不代表业务时间准确。

---

## 六、思考题参考答案（结合本工程）

1. **TIM6 和 TIM10 的输入时钟为什么不同？在哪里核对？**
   两个定时器挂在不同 APB 总线：TIM6 在 APB1，APB1 分频为 /4（42 MHz），按 STM32F4 规则，预分频非 1 时定时器时钟 ×2，得 84 MHz；TIM10 在 APB2，APB2 分频为 /2（84 MHz），定时器时钟 ×2，得 168 MHz。核对位置：CubeMX 的 Clock Configuration 页“APB1 Timer clocks / APB2 Timer clocks”，或代码中 `SystemClock_Config()` 的 `APB1CLKDivider=RCC_HCLK_DIV4`、`APB2CLKDivider=RCC_HCLK_DIV2`，也可用 `HAL_RCCEx_GetPeriphCLKFreq()` 回读。不能把 CPU 主频 168 MHz 直接当 TIM6 输入。

2. **PWM 频率和呼吸周期分别由哪些参数决定？为什么可以只改变呼吸速度？**
   PWM 频率由 TIM10 输入时钟、PSC、ARR 决定：`168 MHz / [(20+1)×(799+1)] = 10 kHz`；呼吸周期由“CCR1 更新间隔 × 到端点所需步数 × 2”决定：基础版 5 ms × (800/4) × 2 = 2 s。两者分属不同时间尺度：PWM 是硬件自动重复的载波，呼吸只是主循环按毫秒节拍改写 CCR1，所以只改步长（4→2）即可改变呼吸周期，而不影响 PWM 频率或 TIM6 的 1 ms 节拍。

3. **LED 低有效，为什么 CCR1 增大时更亮？仪器高电平占空比与有效低电平占空比的关系？**
   本工程 TIM10 用 PWM Mode 1 + Low 极性：CNT < CCR1 时输出低电平，LED 点亮；CCR1 越大，一个周期内低电平时间越长，平均电流越大，所以越亮。有效低电平占空比 = CCR1/800；普通仪器显示的是高电平占空比，二者互补：`高电平占空比 = 1 - 有效低电平占空比 = 1 - CCR1/800`。因此 CCR1=200 时仪器显示 75% 高电平，而 LED 有效占空比是 25%。

4. **`HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_0)` 没有端口参数，为什么能处理 PE0？**
   STM32F4 的 EXTI0~15 线由 SYSCFG_EXTICR 寄存器选择端口来源。PE0 对应 EXTI0，配置为 EXTI 模式时 `HAL_GPIO_Init()` 会把 SYSCFG_EXTICR1 的 EXTI0 字段写成 PORT E。因此中断入口只知道“0 号线触发”，回调只需传 `GPIO_PIN_0`；端口映射已经在初始化时确定。若错误地映射到 PA0，PE0 的下降沿就不会触发本中断。

5. **回调只置标志、主循环再检查标志，是否仍有轮询？这种分工的作用和限制？**
   仍然有轮询：主循环不断检查 `s_key_event` 和 1 ms 时间标志。区别在于中断只负责“捕获时刻”并置标志，消抖、模式切换、灯效计算都在主循环非中断上下文完成。作用是避免在中断里调用阻塞延时或运行整段灯效，保证时序稳定、按键响应及时；限制是事件标志只能表示“发生过候选事件”，不能记录次数，若主循环长时间阻塞，多个边沿会合并成一次，消抖与灯效更新都会被延迟。

6. **主循环加入 1 s 阻塞延时会怎样？**
   按键确认会明显迟钝或漏判：20 ms 低/高电平确认只能在延时结束后才采样，长按可能被当成一次很晚的按下，快速按下-释放可能完全错过；闪烁/呼吸的 CCR1 更新也会被推迟 1 s 以上，出现跳变或周期失真。TIM6 仍按 1 ms 产生中断并累加 `s_ms`，所以计数本身没错，但业务逻辑的时间条件无法及时执行——这正是本工程坚持“中断只置标志、主循环非阻塞轮询”的原因。
