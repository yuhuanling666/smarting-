# 指南者 RGB LED 三原色 + 两两混色

**工程位置：** `E:\we\gongcheng\LED`  
**芯片：** STM32F103VET6（野火“指南者”开发板）  
**已编译文件：** `Firmware\LED_RGB.hex`（与 `MDK-ARM\Objects\LED_RGB.hex` 相同）

---

## 1. 运行效果

上电即开始循环，不需要按键：

| 顺序 | 点亮 | 颜色 | 时间 |
|:---:|------|------|------|
| 1 | PB5 | 红 | 1.0 s |
| 2 | PB0 | 绿 | 1.0 s |
| 3 | PB1 | 蓝 | 1.0 s |
| 4 | PB5 + PB0 | 黄（红 + 绿） | 1.2 s |
| 5 | PB0 + PB1 | 青（绿 + 蓝） | 1.2 s |
| 6 | PB1 + PB5 | 紫（蓝 + 红） | 1.2 s |
| 7 | PB5 + PB0 + PB1 | 白（三色全亮） | 1.5 s |

- 颜色之间**直接切换**，不插入熄灭间隔；
- 白色保持 **1.5 s** 后直接回到红色，开始下一轮；
- 最后这三种颜色一起亮就是白色，不再有全灭停顿。

---

## 2. 引脚依据（原理图第 2 页 LED 部分）

![LED 电路](Doc/LED电路.png)

| 功能 | 网络名 | MCU 引脚 | 限流电阻 | 有效电平 |
|------|--------|----------|----------|----------|
| 红色 | `LED_R` | **PB5** | R26 = 470 Ω | **低电平点亮** |
| 绿色 | `LED_G` | **PB0** | R24 = 330 Ω | **低电平点亮** |
| 蓝色 | `LED_B` | **PB1** | R44 = 100 Ω | **低电平点亮** |

RGB 灯为**共阳极**，公共端接 3V3，所以：

- 引脚输出 **0** → LED 亮；
- 引脚输出 **1** → LED 灭。

程序里 `led_set()` 一次写 `GPIOB->BSRR`，同时更新三路，不会出现中间状态。

---

## 3. 目录说明

```text
E:\we\gongcheng\LED\
├── MDK-ARM\
│   ├── LED_RGB.uvprojx          Keil 工程（ARM Compiler 5 / AC5）
│   ├── Objects\LED_RGB.hex      编译生成的 HEX
│   ├── Listings\                编译列表
│   └── DebugConfig\             调试配置
├── User\
│   └── main.c                   全部业务代码
├── Startup\
│   └── startup_stm32f103.s      STM32F103 高密度启动文件
├── Firmware\
│   └── LED_RGB.hex              复制出来、方便烧录的 HEX
├── Doc\
│   └── LED电路.png              从原理图截取的 LED 部分
└── README.md                    本说明
```

工程**不依赖 ST 标准外设库和 CMSIS 头文件**，只包含 `main.c` 和一个启动文件，直接操作寄存器。

---

## 4. Keil 编译结果

已在本机 `E:\we\UV4\UV4.exe`（ARMCC V5.05 update 2）实际编译通过：

```text
Rebuild target 'LED_RGB'
assembling startup_stm32f103.s...
compiling main.c...
linking...
Program Size: Code=596 RO-data=336 RW-data=4 ZI-data=1028
FromELF: creating hex file...
".\Objects\LED_RGB.axf" - 0 Error(s), 0 Warning(s).
```

### 自己重新编译

1. 双击打开 `MDK-ARM\LED_RGB.uvprojx`；
2. 按 **F7**（Project → Rebuild all target files）；
3. 看到 `0 Error(s), 0 Warning(s)` 即可；
4. 新的 HEX 在 `MDK-ARM\Objects\LED_RGB.hex`。

> 如果提示找不到器件，安装 Keil 器件包 **Keil.STM32F1xx_DFP**（本机已安装 2.4.1）。
> 如果 Keil 是 5.37 以上、只带 AC6，在 `Options for Target → Target → ARM Compiler` 改成 **Arm Compiler 6** 再编译，代码不用改。

---

## 5. 用 mcuisp 烧录

> **先说明：mcuisp 是串口 ISP 下载工具，不是编译器。**
> 它只负责把 Keil 编译出来的 `.hex` 写进 STM32；编译这一步已经用 Keil 完成。

1. 用 USB 线接开发板的 **USB 转串口** 口（板载 CH340，不是 USB-Device 口）；
2. 打开桌面上的 `mcuisp.exe`；
3. Port 选择 CH340 对应的 COM 口，Baud 选 **115200**；
4. 勾选 **DTR 低电平复位，RTS 高电平进 BootLoader**；
5. 文件选择（mcuisp 当前已指向第一项，两项内容完全相同）：
   ```
   E:\we\gongcheng\LED\MDK-ARM\Objects\LED_RGB.hex
   E:\we\gongcheng\LED\Firmware\LED_RGB.hex
   ```
6. 点 **开始编程**，几秒后提示成功，程序自动运行。

当前电脑**没有检测到串口**，所以要先插好板子的 USB 转串口线，mcuisp 里才会出现 COM 口。桌面上的 `mcuispConfig.ini` 已指向本工程的 HEX，但**串口号需要按实际选择**。

---

## 6. 想改效果，只改 `main.c` 开头这几行

```c
#define SINGLE_ON_MS      1000U   /* 单色点亮时间 */
#define MIX_ON_MS         1200U   /* 两两混色时间 */
#define WHITE_ON_MS       1500U   /* 最后的白色时间 */
```

- 想快一点：三个值一起减小，例如 `500 / 600 / 800`；
- 想上电先全灭停一下：在 `main()` 的 `for (;;)` 前加
  ```c
  led_set(0UL);
  delay_ms(1000U);
  ```
- 想改白色持续时间，只改 `WHITE_ON_MS`；
- 想去掉白色，把 `show_color(LED_ALL, WHITE_ON_MS);` 这一行删掉即可。

---

## 7. 常见问题

| 现象 | 排查 |
|------|------|
| 三个灯都不亮 | 是否烧的是本工程；按一下复位键；确认板子是“指南者”且 RGB 灯跳帽正常 |
| 颜色顺序不对 | 本工程按原理图 PB5=红、PB0=绿、PB1=蓝；确认没有烧成 `fengming` 工程的旧 HEX |
| 某个颜色不亮 | 对应限流电阻/灯珠支路；PB0、PB1、PB5 是否被其他程序复用 |
| mcuisp 找不到 COM | 先插板子的 USB 转串口口，装 CH340 驱动；设备管理器确认端口号 |
| mcuisp 下载失败 | 检查 DTR/RTS 选项、Baud 115200、BOOT0 跳帽默认即可（板载一键下载电路） |
| Keil 编译报启动文件找不到 | 确认 `Startup\startup_stm32f103.s` 存在，工程里路径是 `..\Startup\startup_stm32f103.s` |

---

## 8. 代码要点

- **时钟**：HSE 8 MHz 经 PLL ×9 得到 72 MHz；晶振异常时自动退回 HSI 8 MHz，不会卡死。
- **延时**：SysTick 轮询 `COUNTFLAG` 做 1 ms 基准，不占用中断，也不依赖标准库。
- **LED**：共阳极低电平点亮，`led_set()` 用一次 `BSRR` 写入完成“亮的拉低、灭的拉高”；颜色直接切换，没有全灭间隔。
- **白色**：PB5、PB0、PB1 同时输出低电平，三个灯一起亮，持续 1.5 s。
- **启动文件**：标准 STM32F103 高密度向量表，`SystemInit()` 在 `main.c` 中提供空实现，真正时钟配置在 `clock_init()`。
