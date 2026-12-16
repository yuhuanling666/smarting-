# RGB LED 演示 + K1/K2 控制

> **FreeRTOS V9.0.0 版本：** `MDK-ARM/FreeRTOS_LED_RGB.uvprojx` / `User/main_led_freertos.c`。
> 本文件描述的原版工程保持不变；旧/新对照和移植说明见 [FreeRTOS说明.md](FreeRTOS说明.md)。

**工程位置：** `E:\we\gongcheng\Demo_Code`  
**Keil 工程：** `MDK-ARM\LED_RGB.uvprojx`  
**源码：** `User\main_led.c`  
**HEX：** `Firmware\LED_RGB.hex`

> 加入 K1/K2 之前的原版 LED 已单独保留，见 `LED_原版说明.md`；本文件对应的是带按键控制的新版。

---

## 1. 功能

上电后 RGB 灯自动循环：

```text
红 1.0s -> 绿 1.0s -> 蓝 1.0s
-> 黄(红+绿) 1.2s -> 青(绿+蓝) 1.2s -> 紫(蓝+红) 1.2s
-> 白(三色全亮) 1.5s -> 回到红色
```

颜色之间**没有熄灭间隔**，白色结束后直接切换回红色。

### K1：控制 LED 亮/灭

- 按一下 K1：RGB 灯**立刻全灭**，演示暂停（后台仍继续计时）；
- 再按一下 K1：恢复显示**当前阶段**的颜色；
- 不会因为按下 K1 而让程序卡住。

### K2：控制蜂鸣器间歇响/停

- 按一下 K2：蜂鸣器开始**间歇响**（响 200ms、停 300ms，循环）；
- 再按一下 K2：蜂鸣器**停止**；
- 蜂鸣器与 LED 相互独立，LED 全灭时也可以让蜂鸣器响。

上电默认状态：**LED 演示运行，蜂鸣器关闭**。

### USART1 串口回显（只回显最后一个字符）

- 上电或按 RESET 后，固件会通过 USART1 主动发送三行启动提示（与参考图一致）：

  ```text
  Task06 USART1 RXNE interrupt echo
  Baud 115200 8-N-1, type a char, MCU echoes it back.
  KEY1 toggles LED, KEY2 toggles BEEP (task6 kept).
  ```

- 串口参数：**115200，8 数据位，无校验，1 停止位**。
  MCU 的 **PA9 = USART1_TX、PA10 = USART1_RX**，经板上 CH340 连到电脑（COM3）。
- 固件已使能 **USART1 RXNE 接收中断 + IDLE 空闲中断**：
  每收到一个字节只记录下来，不立即显示；等一整段连续数据发送结束（串口空闲）后，
  才把**最后一个字节**回显到接收区。
- 例如在发送区输入 `123456` 并发送，接收区只显示 `6`；
  用“发送文件”发送整个文件时，也只显示文件最后一个字符。
- **串口控制命令：**
  - 发送字符 **`1`**：切换一次 LED 的亮/灭（效果和按 K1 一样）
  - 发送字符 **`0`**：切换一次蜂鸣器的开/关（效果和按 K2 一样）
  - 每收到一个 `1` 或 `0` 就会切换一次，连续发送多个会在下一次 10ms SysTick 节拍内按奇数次/偶数次合并处理。
  - 在野火助手里正常用“手动发送”发送即可；不要勾选“十六进制发送”，否则发出的不是字符 `1`/`0`。
- 如果发送内容末尾带回车/换行（`\r` 或 `\n`），那么回显的是这个最后的换行，
  接收区看起来可能只是多了一个空行。
- **重要：** 启动提示是板子上电/复位时主动发送的。要看到这三行，
  必须先点调试助手的 **“打开串口”**，再按板子上的 RESET（或重新上电）；
  如果先复位、后打开串口，提示已经发送完毕，接收区会看不到，需要再按一次 RESET。
- K1/K2 原来的 LED/蜂鸣器控制不受影响（对应 `task6 kept`）。

---

## 2. 按键与硬件

| 功能 | 网络名 | MCU 引脚 | 有效电平 | 原理图依据 |
|------|--------|----------|----------|------------|
| K1 | `KEY1` | **PA0** | **按下为高** | 4.7K 下拉到 GND，按键接 3V3，经 1K 到 PA0 |
| K2 | `KEY2` | **PC13** | **按下为高** | 4.7K 下拉到 GND，按键接 3V3，经 1K 到 PC13 |
| 蜂鸣器 | `BEEP` | **PA8** | **高电平响** | PA8 经 1K 驱动 NPN Q4，有源蜂鸣器接 3V3 |
| 红色 LED | `LED_R` | **PB5** | **低电平亮** | 共阳极 3V3，R26 = 470R |
| 绿色 LED | `LED_G` | **PB0** | **低电平亮** | 共阳极 3V3，R24 = 330R |
| 蓝色 LED | `LED_B` | **PB1** | **低电平亮** | 共阳极 3V3，R44 = 100R |

LED 颜色变化与按键扫描改由 **SysTick 10ms 定时中断**驱动：
每 10ms 推进一次 LED 颜色计时，并扫描一次 K1/K2；连续 **2 次**（约 20ms）
状态一致才确认按下，带消抖。主循环不再使用阻塞延时，因此颜色切换期间
按键也能及时响应，颜色顺序和停留时间保持不变。

---

## 3. 编译结果

已用本机 Keil ARMCC 5 实际全编译通过：

```text
Rebuild target 'LED_RGB'
assembling startup_stm32f103.s...
compiling main_led.c...
linking...
Program Size: Code=1656 RO-data=512 RW-data=28 ZI-data=1028
FromELF: creating hex file...
".\Objects\LED_RGB.axf" - 0 Error(s), 0 Warning(s).
```

重新编译：打开 `MDK-ARM\LED_RGB.uvprojx`，按 **F7**。

---

## 4. 烧录

> mcuisp 只负责串口下载，不负责编译；编译已经用 Keil 完成。

1. 用 USB 线接开发板的 **USB 转串口** 口（板载 CH340）；
2. 打开桌面 `mcuisp.exe`；
3. 端口选择 CH340 对应的 COM 口，Baud = **115200**；
4. 勾选 **DTR 低电平复位，RTS 高电平进 BootLoader**；
5. 选择：
   ```
   E:\we\gongcheng\Demo_Code\Firmware\LED_RGB.hex
   ```
6. 点 **开始编程**，完成后程序自动运行。

> **已实测：** 2026-12-09 通过 COM3 @115200 烧录成功，mcuisp 提示“命令执行完毕，一切正常”，程序已从 0x08000000 开始运行。  
> 烧录成功截图：`Doc\烧录成功_2026-12-09.png`

本次“间歇响”版本已重新编译，HEX 已更新；烧录步骤与上面相同。

---

## 5. 代码位置

- 时钟、LED、蜂鸣器、按键、LED/按键时基：`User\main_led.c`
  （LED 状态机与按键扫描在 `SysTick_Handler` 中每 10ms 执行一次）
- 启动文件：`Startup\startup_stm32f103.s`
- 工程不依赖 ST 标准库/CMSIS，只操作寄存器。

想改颜色时间，改 `main_led.c` 开头：

```c
#define SINGLE_ON_MS      1000U
#define MIX_ON_MS         1200U
#define WHITE_ON_MS       1500U
```

想改按键消抖/扫描速度：

```c
#define KEY_SCAN_MS          10U
#define KEY_DEBOUNCE_TICKS    2U
```
想改蜂鸣器节奏：

```c
#define BEEP_ON_MS           200U
#define BEEP_OFF_MS          300U
```