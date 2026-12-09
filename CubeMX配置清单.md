# CubeMX 配置清单

> 本工程用 CubeMX 生成 CMake 工程，但**屏幕驱动（FSMC）是手工加的**，
> CubeMX 不认识它，每次 `GENERATE CODE` 都会破坏 3 处，必须手工恢复。
> 本文档是配置的唯一依据，照着做即可。

---

## 0. 一句话结论

| 类型 | 内容 |
|---|---|
| **必须设对** | PC0~PC2 继电器 **Output level = High**；PA4=ADC1_IN4；PA6/PA7=TIM3_CH1/CH2；PA9/PA10=USART1；PB10/PB11=USART3 |
| **必须做** | 生成代码后恢复 **3 处 FSMC 相关**（见第 3 节），否则屏不亮 |
| **千万不要做** | 不要配 FSMC；不要把 PA6/PA7 当普通 GPIO；不要配 PC6/PC7 |

---

## 1. 引脚总表

### 1.1 继电器（3 路，低电平触发）

| 引脚 | 模式 | 参数 | 备注 |
|---|---|---|---|
| **PC0** | GPIO_Output | 推挽 / 无上下拉 / Low speed / **Output level = High** | 继电器 CH1 |
| **PC1** | GPIO_Output | 同上 | 继电器 CH2（报警时排风扇） |
| **PC2** | GPIO_Output | 同上 | 继电器 CH3 |

> ⚠️ **Output level 必须是 High**。模块是低电平触发，High 才是断开。
> CubeMX 默认是 Low，生成出来是 `GPIO_PIN_RESET`，上电瞬间 3 路会一起吸合。
>
> 验证：生成后打开 `Core/Src/gpio.c`，继电器那行应是
> `HAL_GPIO_WritePin(GPIOC, RELAY1_Pin|RELAY2_Pin|RELAY3_Pin, GPIO_PIN_SET);`

### 1.2 蜂鸣器 / 指示灯

| 引脚 | 模式 | 参数 | 备注 |
|---|---|---|---|
| **PF8** | GPIO_Output | 推挽 / 无上下拉 / Low / **Output level = Low** | **蜂鸣器**（经 S8550，高电平响） |
| PC9 | GPIO_Output | 推挽 / 无上下拉 / Low / Output level = Low | 状态灯（高电平亮） |
| PF9 | GPIO_Output | 推挽 / 无上下拉 / Low / **Output level = High** | 板载 LED0（低电平亮） |
| PF10 | GPIO_Output | 推挽 / 无上下拉 / Low / **Output level = High** | 板载 LED1（低电平亮） |

> 📌 **蜂鸣器在 PF8，不是 PC8**。工程早期把 BEEP 配在 PC8（那是 SDIO_D0），
> 实测无声；用 SWD 直接驱动 PF8 立刻响。
> `app_alarm.c` 里自行定义并初始化 PF8，**不依赖 CubeMX 的 `BEEP_Pin` 宏**，
> 所以你在 CubeMX 里配不配 PF8 都能工作。建议还是配上，保持 `main.h` 宏和实际一致。

### 1.3 空余引脚（可删，也可留着）

| 引脚 | 说明 |
|---|---|
| PC3 / PC4 / PC5 | 原继电器 CH4~CH6，现只用 3 路。**以后要上 LAN8720（PC4/PC5 = RXD0/RXD1）或 WM8978（PC3 = I2S_SDIN）必须先删**，否则抢线 |
| PC8 | 工程早期误配成蜂鸣器，实际空余 |
| PC6 / PC7 | 原调光 TIM8，功能已取消，**不要**再配回来 |

### 1.4 模拟 / 定时器（粉尘传感器）

| 引脚 | 模式 | 参数 |
|---|---|---|
| **PA4** | ADC1_IN4 | 12 bit、**480 cycles**、触发源 **T3_TRGO**、**下降沿**、单次非扫描、右对齐 |
| **PA6** | TIM3_CH1 | PWM Generation CH1；PSC **83**、ARR **9999**、Pulse **319**（→ 320 µs 高 / 10 ms） |
| **PA7** | TIM3_CH2 | PWM Generation CH2；Pulse **280**（采样点）；**TRGO = OC2REF** |

> ⚠️ PA6/PA7 必须是 TIM3 的复用功能，**不能**配成普通 GPIO，否则 LED 不亮 / ADC 无触发。
> PA4 只需 `ADCx_IN4`，不要被 DAC/SPI1 占用（CubeMX 会自动避让，只要不主动配 DAC1_OUT）。

### 1.5 串口

| 引脚 | 外设 | 参数 |
|---|---|---|
| **PA9 / PA10** | USART1 | **115200** 8N1，开启 NVIC 全局中断（单字节接收用 `HAL_UART_Receive_IT`） |
| **PB10 / PB11** | USART3 | **115200** 8N1，开启 NVIC 全局中断 |

### 1.6 时钟

| 项目 | 值 |
|---|---|
| HSE | 8 MHz 晶振 |
| PLL | M=8, N=336, P=2, Q=4 |
| SYSCLK | **168 MHz** |
| AHB / APB1 / APB2 | 1 / 4 / 2 → 168 / 42 / 84 MHz |
| FLASH_LATENCY | **5** |

> 注意 APB2 = 84 MHz，ADC 时钟 = PCLK2/4 = **21 MHz**（低于 36 MHz 上限）。

### 1.7 工具链

| 项目 | 值 |
|---|---|
| Toolchain | **CMake** |
| 应用结构 | Advanced（工程已按此生成，切换会打乱目录） |

---

## 2. 不要做的事

1. **不要配 FSMC**：屏用正点原子 `lcd.c` 自己初始化 PD/PE/PF12/PG12 + 背光 PB15。
   一旦在 CubeMX 里配了 FSMC，会和 `lcd.c` 抢配置。
2. **不要配 DAC**：PA4 是 `DAC1_OUT` 的复用脚，配了会顶掉 ADC1_IN4。
3. **不要把 PA6/PA7 配成 GPIO_Output**。
4. **不要配 PC6/PC7（TIM8）**，调光功能已删除。
5. **不要改 Toolchain**（保持 CMake），否则 `cmake/stm32cubemx/` 会重新生成。

---

## 3. ⚠️ 生成代码后必须手工恢复的 3 处

CubeMX 不认识 FSMC 屏驱动，每次 `GENERATE CODE` 都会破坏这 3 处。
**漏任何一条，编译报错或屏不亮。**

### 3.1 打开 HAL_SRAM 模块

`Core/Inc/stm32f4xx_hal_conf.h`：

```c
/* #define HAL_SRAM_MODULE_ENABLED */     ← 被注释掉，改成下面
#define HAL_SRAM_MODULE_ENABLED
```

### 3.2 恢复被删掉的 4 个驱动文件

`Drivers/STM32F4xx_HAL_Driver/` 下的这些文件会被 CubeMX 删除：

```
Inc/stm32f4xx_hal_sram.h
Inc/stm32f4xx_ll_fsmc.h
Src/stm32f4xx_hal_sram.c
Src/stm32f4xx_ll_fsmc.c
```

恢复（本仓库已提交过这些文件）：

```powershell
cd C:\Users\Lenovo\Desktop\STM32_Study\F407_esp8266
git checkout -- Drivers/
```

### 3.3 把两个源文件加回 CMake

`cmake/stm32cubemx/CMakeLists.txt` 的 `STM32_Drivers_Src` 里加回：

```cmake
set(STM32_Drivers_Src
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/Src/system_stm32f4xx.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_sram.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_ll_fsmc.c
    ...
```

### 3.4 检查继电器宏名

CubeMX 重新生成后，`Core/Inc/main.h` 里的宏可能变成 `RELAY1_Pin ~ RELAY6_Pin`
（取决于你给的 Label）。`Core/Src/app_relay.c` 的引脚表要跟着改：

```c
static const uint16_t k_relay_pin[APP_RELAY_COUNT] = {
    RELAY1_Pin, RELAY2_Pin, RELAY3_Pin
};
```

---

## 4. 生成后的自检清单（照着做）

```powershell
cd C:\Users\Lenovo\Desktop\STM32_Study\F407_esp8266

# ① 确认 3 处恢复都做了
Select-String -Path Core\Inc\stm32f4xx_hal_conf.h -Pattern "^#define HAL_SRAM_MODULE_ENABLED"
Test-Path Drivers\STM32F4xx_HAL_Driver\Src\stm32f4xx_hal_sram.c
Select-String -Path cmake\stm32cubemx\CMakeLists.txt -Pattern "hal_sram.c"

# ② 确认继电器初值是 SET（High = 断开）
Select-String -Path Core\Src\gpio.c -Pattern "RELAY" -Context 0,1

# ③ 编译（必须零告警）
cmake --build build\Debug

# ④ 烧录
python -m pyocd flash -t stm32f407zg -f 500k build\Debug\F407_esp8266.elf
```

### 开机日志应有的内容（串口 COM5，115200）

```
adc: calibration timeout, using factory trim     ← 正常，本板 CAL 位不自清零
net: stored wifi 'xxx', auto connect
LCD ID:5310
lcd: panel ok, id=0x5310, 320x480 portrait
touch: cal loaded ...
F407_esp8266 ready. type 'help' for commands.
net: server ready at http://x.x.x.x/
```

### 功能抽检

```
status            → RELAY=0x00 [000] NET=READY <IP>
mode 7            → RELAY=0x07 [111]
mode 0            → RELAY=0x00 [000]
dust              → raw/VO/PM 有数值，LV=NORMAL
```

屏幕应显示：3 个继电器方块 + PM/TH/等级 + WiFi/IP + `ALL OFF` / `WiFi SET` 两个按钮。

---

## 5. 常见误配的后果

| 误配 | 现象 |
|---|---|
| PC0~PC2 的 Output level 没设 High | 上电瞬间 3 路继电器全吸合 |
| 配了 FSMC | `lcd.c` 与 HAL 抢配置，屏花屏或不亮 |
| 配了 DAC（PA4 = DAC1_OUT） | 粉尘 ADC 恒读 0 或乱值 |
| PA6/PA7 当成普通 GPIO | 粉尘 LED 不亮 / ADC 无触发，PM 恒 0 |
| PA4 采样时间改成 15 cycles | ADC 读数偏低、跳变大 |
| 忘了恢复 `HAL_SRAM_MODULE_ENABLED` | 编译报 `SRAM_HandleTypeDef` 未定义 |
| 忘了 `git checkout -- Drivers/` | 链接找不到 `HAL_SRAM_Init`，屏不亮 |
| USART3 没开 NVIC | ESP8266 收不到数据，`NET=FAILED` |
| SYSCLK 改成 84 MHz | 所有定时参数失效（TIM3 周期不对，粉尘采样点偏移） |

---

## 6. 蜂鸣器 PF8 在 CubeMX 里的配置（已于 2026-12-09 完成）

**当前状态**：CubeMX 里已删除 PC8、新增 PF8（Label = `BEEP`），
生成后 `main.h` 为 `BEEP_Pin = GPIO_PIN_8` / `BEEP_GPIO_Port = GPIOF`，与硬件一致。

这样 `main.h` 里会有 `BEEP_Pin = GPIO_PIN_8` / `BEEP_GPIO_Port = GPIOF`，
和实际硬件一致，便于阅读。

注意：
- 代码里 `app_alarm.c` 用的是自己定义的 `BEEP_PORT` / `BEEP_PIN`，
  和 `main.h` 的 `BEEP_Pin` / `BEEP_GPIO_Port` **是不同名字，不会冲突**
- 配不配都能工作，只是文档一致性更好
- 如果配了，记得把 PC8 的 GPIO_Output 删掉（避免误以为是蜂鸣器）

---

## 7. 重新生成记录（实测归档）

### 2026-12-09 第二次生成：删除 PC8、蜂鸣器改配 PF8

**生成后检查结果（3 处全被破坏，与清单第 3 节一致）**

| 检查项 | 生成后状态 | 恢复动作 |
|---|---|---|
| `HAL_SRAM_MODULE_ENABLED` | `/* #define ... */` 被注释 | 取消注释 |
| `Drivers/.../stm32f4xx_hal_sram.{c,h}` | 文件被删除 | `git checkout -- Drivers/` |
| `Drivers/.../stm32f4xx_ll_fsmc.{c,h}` | 文件被删除 | 同上 |
| `CMakeLists.txt` 的 hal_sram.c / ll_fsmc.c | 被移除 | 手工加回 |

**生成结果核对（这次用户配置正确，无需再改）**

```
main.h : BEEP_Pin = GPIO_PIN_8 / BEEP_GPIO_Port = GPIOF   （PC8 已移除）
gpio.c : 继电器初值 GPIO_PIN_SET（低电平触发模块 High = 断开）
app_relay.c : k_relay_pin[] = RELAY1_Pin/RELAY2_Pin/RELAY3_Pin  与生成宏一致
app_alarm.c : 自带的 PF8 初始化与 BEEP_Pin 同脚，不冲突
```

**烧录后实测**

| 项目 | 结果 |
|---|---|
| LCD | `lcddev 320×480 id=0x5310`，`app_lcd s_ok=1` → FSMC 恢复成功 |
| 继电器 | `GPIOC ODR PC0/1/2 = 1/1/1`，`s_mode=0x00`（全部断开） |
| 空闲 | PF8=0、PC9=0 |
| 报警 | `lv=ALARM`，CH2 吸合 `mode=0x02` |
| 蜂鸣器 | PF8 采样 207 次 / 跳变 6 次 / **高电平 29%**（设计 200ms响+400ms停 = 33%） |
| 解除 | `lv=NORMAL`，PF8=0（约 10 s 后自动解除） |
| 配置 | `s_th=150`、零点 2200mV 均保持 → **CubeMX 不碰 Flash 配置区** |

**结论**：CubeMX 重新生成只会破坏**程序区 + FSMC 驱动**，
`sector 6/9/10/11` 里的 WiFi 账号、阈值、零点、继电器状态每次都能保住。

### 2026-12-07 第一次生成：修正继电器 Output level

- 用户把 PC0~PC2 的 Output level 从 Low 改成 **High**（低电平触发模块，High 才是断开）
- 标签由 `RELAY/RELAYC1~C5` 变为 `RELAY1~RELAY6` → `app_relay.c` 引脚表同步改名
- 同样出现 3 处 FSMC 破坏，恢复方式同上

### 每次生成后的固定动作（三行命令）

```powershell
cd C:\Users\Lenovo\Desktop\STM32_Study\F407_esp8266
# ① 打开 HAL_SRAM（手工改 stm32f4xx_hal_conf.h 的注释）
git checkout -- Drivers/          # ② 恢复 4 个驱动文件
# ③ 把 hal_sram.c / ll_fsmc.c 加回 cmake/stm32cubemx/CMakeLists.txt
cmake --build build\Debug
python -m pyocd flash -t stm32f407zg -f 500k build\Debug\F407_esp8266.elf
```
