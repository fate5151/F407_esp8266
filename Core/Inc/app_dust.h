/**
  ******************************************************************************
  * @file    app_dust.h
  * @brief   GP2Y1010 粉尘采集：ADC 读取 → 9 点中位数 → PM 换算 → 回差报警状态机
  ******************************************************************************
  */

#ifndef __APP_DUST_H
#define __APP_DUST_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#define APP_DUST_TH_DEFAULT 150u   /* 默认报警阈值 ug/m3 */

/* 无尘零点：传感器干净空气时 VO ≈ 900 mV（GP2Y1010 特性曲线） */
#define APP_DUST_VO_ZERO    900u

/* 无信号判据：本模块是 1:11 分压，无尘时 AOUT ≈ 820/11 ≈ 82 mV → raw ≈ 100。
   所以正常读数本身就很低，不能用"raw 小"判故障。
   只有接近 ADC 两端（断线浮空乱跳 / 短路到地或 3.3V）才算无信号 */
#define APP_DUST_RAW_MIN    12u
#define APP_DUST_RAW_MAX    4080u
#define APP_DUST_NOSIG_MS   10000u

typedef enum
{
    APP_DUST_LEVEL_NORMAL = 0,
    APP_DUST_LEVEL_WARN,
    APP_DUST_LEVEL_ALARM,
    APP_DUST_LEVEL_NOSIG          /* 传感器无信号：没接 / LED 或光路坏了 */
} app_dust_level_t;

/* 清空滤波窗口，状态复位到 NORMAL */
void app_dust_init(void);

/* ADC 自校准。本工程 HAL 版本没有 HAL_ADCEx_Calibration_Start()，
   这里按 RM0090 手动置位 CAL；必须在 HAL_ADC_Start() 之前调用 */
void app_dust_calibrate(void);

/* 主循环 10 ms 时基调用：有新数据就采样一次，然后推进状态机 */
void app_dust_task(void);

uint16_t app_dust_pm(void);          /* 中位数换算后的浓度 ug/m3 */
uint16_t app_dust_raw(void);         /* 最近一次 ADC 原始值 */
app_dust_level_t app_dust_level(void);

/* 1 = 传感器有正常信号；0 = raw 长时间贴着 ADC 两端（未接 / 短路） */
uint8_t app_dust_signal_ok(void);

/* 还原后的传感器原始输出 VO(mV)，调试用 */
uint16_t app_dust_vo_mv(void);

/* 无尘零点校准：在干净空气里调用一次，把当前 VO 当零点并存 Flash */
void app_dust_zero_cal(void);
uint16_t app_dust_vo_zero(void);

uint16_t app_dust_threshold(void);
void app_dust_set_threshold(uint16_t th);

const char *app_dust_level_name(app_dust_level_t lv);

/* 强制控制 ILED（PA6），排查"读不到数"是接线问题还是模块问题：
   on = 1 常亮 / 0 常灭 / 2 恢复 TIM3 PWM */
void app_dust_force_led(uint8_t on);

#ifdef __cplusplus
}
#endif

#endif /* __APP_DUST_H */
