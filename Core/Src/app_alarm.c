/**
  ******************************************************************************
  * @file    app_alarm.c
  * @brief   蜂鸣器（PC8，经 S8050）与状态灯（PC9）的报警指示，
  *          并在 ALARM 时自动闭合排风扇（CH2，T9 联动）
  ******************************************************************************
  */

#include "app_alarm.h"
#include "app_dbg.h"
#include "app_relay.h"
#include "main.h"

/* 状态灯 PC9 高电平亮。
   蜂鸣器在探索者 F407 上实际接的是 **PF8**（经 S8550 驱动，高电平响）。
   工程早期的 CubeMX 配置把它写成了 PC8（那是 SDIO_D0），实测 PC8 无声、
   PF8 有声，故这里直接按 PF8 初始化，不依赖 CubeMX 生成的 BEEP_Pin 宏，
   这样重新生成代码也不会被改回去。 */
#define BEEP_PORT  GPIOF
#define BEEP_PIN   GPIO_PIN_8

#define BEEP_ON()  HAL_GPIO_WritePin(BEEP_PORT, BEEP_PIN, GPIO_PIN_SET)
#define BEEP_OFF() HAL_GPIO_WritePin(BEEP_PORT, BEEP_PIN, GPIO_PIN_RESET)
#define LED_ON()   HAL_GPIO_WritePin(LED2_GPIO_Port, LED2_Pin, GPIO_PIN_SET)
#define LED_OFF()  HAL_GPIO_WritePin(LED2_GPIO_Port, LED2_Pin, GPIO_PIN_RESET)

#define ALARM_BEEP_ON_MS    200u    /* ALARM：200 ms 响 / 400 ms 停 */
#define ALARM_BEEP_CYCLE_MS 600u
#define WARN_BLINK_MS       500u    /* WARN：状态灯 1 Hz 慢闪 */
#define FAN_CHANNEL         2u      /* 排风扇接 CH2 */

static uint8_t s_fan_latched;       /* 已强制打开过排风扇 */
static uint8_t s_fan_saved;         /* 强制前的 CH2 状态，解除时恢复 */

/* PF8 在 CubeMX 里没配（生成的是 PC8），这里自己初始化 */
static void beep_gpio_init(void)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_GPIOF_CLK_ENABLE();
    HAL_GPIO_WritePin(BEEP_PORT, BEEP_PIN, GPIO_PIN_RESET);
    g.Pin = BEEP_PIN;
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(BEEP_PORT, &g);
}

void app_alarm_init(void)
{
    beep_gpio_init();
    BEEP_OFF();
    LED_OFF();
    s_fan_latched = 0u;
    s_fan_saved = 0u;
}

/* 报警时自动排风；报警期间持续强制开着（用户手动关掉也会马上再打开，
   安全优先），解除后恢复用户原来的开关状态 */
static void fan_interlock(app_dust_level_t lv)
{
    if (lv == APP_DUST_LEVEL_ALARM)
    {
        if (s_fan_latched == 0u)
        {
            s_fan_saved = (uint8_t)((app_relay_mode() >> (FAN_CHANNEL - 1u)) & 1u);
            s_fan_latched = 1u;
            dbg_printf("alarm: fan CH%u forced ON\r\n", (unsigned)FAN_CHANNEL);
        }

        /* 每个 tick 重新确认：期间被手动关掉也立刻拉回来 */
        if (((app_relay_mode() >> (FAN_CHANNEL - 1u)) & 1u) == 0u)
        {
            app_relay_set_channel(FAN_CHANNEL, 1u);
        }
    }
    else if (s_fan_latched != 0u)
    {
        app_relay_set_channel(FAN_CHANNEL, s_fan_saved);
        s_fan_latched = 0u;
        dbg_printf("alarm: fan CH%u restored to %s\r\n", (unsigned)FAN_CHANNEL,
                   s_fan_saved ? "ON" : "OFF");
    }
}

void app_alarm_task(app_dust_level_t lv)
{
    uint32_t tick = HAL_GetTick();

    fan_interlock(lv);

    switch (lv)
    {
    case APP_DUST_LEVEL_ALARM:
        if ((tick % ALARM_BEEP_CYCLE_MS) < ALARM_BEEP_ON_MS)
        {
            BEEP_ON();
        }
        else
        {
            BEEP_OFF();
        }
        LED_ON();
        break;

    case APP_DUST_LEVEL_WARN:
        BEEP_OFF();
        if (((tick / WARN_BLINK_MS) & 1u) != 0u)
        {
            LED_ON();
        }
        else
        {
            LED_OFF();
        }
        break;

    default:
        BEEP_OFF();
        LED_OFF();
        break;
    }
}
