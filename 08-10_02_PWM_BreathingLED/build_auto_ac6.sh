#!/usr/bin/env bash
# 可选：不打开 Keil 界面，直接用 ARM Compiler 6 生成固件（与 Keil 工程等价）
set -e
ROOT="$(cd "$(dirname "$0")" && pwd)"
AC6="D:/QY/ARM/ARMCLANG/bin"
OUT="$ROOT/build_auto"
mkdir -p "$OUT"

CFLAGS=(--target=arm-arm-none-eabi -mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard
        -std=c11 -O2 -g -ffunction-sections -fdata-sections
        -DUSE_HAL_DRIVER -DSTM32F407xx -DAUTO_DEMO=1
        -I"$ROOT/Core/Inc"
        -I"$ROOT/Drivers/STM32F4xx_HAL_Driver/Inc"
        -I"$ROOT/Drivers/STM32F4xx_HAL_Driver/Inc/Legacy"
        -I"$ROOT/Drivers/CMSIS/Device/ST/STM32F4xx/Include"
        -I"$ROOT/Drivers/CMSIS/Include")

OBJS=()
compile() {
  local src="$1"
  local base="${src##*/}"
  local obj="$OUT/${base%.c}.o"
  "$AC6/armclang.exe" "${CFLAGS[@]}" -c "$src" -o "$obj"
  OBJS+=("$obj")
}

for f in main app stm32f4xx_it stm32f4xx_hal_msp system_stm32f4xx; do
  compile "$ROOT/Core/Src/$f.c"
done
for f in stm32f4xx_hal_rcc stm32f4xx_hal_rcc_ex stm32f4xx_hal_flash \
         stm32f4xx_hal_flash_ex stm32f4xx_hal_flash_ramfunc \
         stm32f4xx_hal_gpio stm32f4xx_hal_dma stm32f4xx_hal_dma_ex \
         stm32f4xx_hal_pwr stm32f4xx_hal_pwr_ex stm32f4xx_hal_cortex \
         stm32f4xx_hal stm32f4xx_hal_exti stm32f4xx_hal_tim stm32f4xx_hal_tim_ex; do
  compile "$ROOT/Drivers/STM32F4xx_HAL_Driver/Src/$f.c"
done

"$AC6/armasm.exe" --cpu=Cortex-M4.fp -I"$ROOT/Core/Inc" \
  "$ROOT/MDK-ARM/startup_stm32f407xx.s" -o "$OUT/startup.o"
OBJS+=("$OUT/startup.o")

"$AC6/armlink.exe" --cpu=Cortex-M4.fp --entry=Reset_Handler --remove \
  --scatter "$ROOT/MDK-ARM/08-10-02_PWM_BreathingLED/08-10-02_PWM_BreathingLED.sct" \
  --libpath "D:/QY/ARM/ARMCLANG/lib" \
  --map --list "$OUT/link.map" \
  -o "$OUT/firmware.axf" "${OBJS[@]}"

"$AC6/fromelf.exe" --i32combined --output "$OUT/firmware_auto.hex" "$OUT/firmware.axf"
"$AC6/fromelf.exe" --bin --output "$OUT/firmware_auto.bin" "$OUT/firmware.axf"
echo "BUILD OK: $OUT/firmware_auto.hex"
