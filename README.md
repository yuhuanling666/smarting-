# 野火 F103 指南者：DHT11 温湿度读取 + 串口输出

> **FreeRTOS V9.0.0 版本已新增（2026-12-16）**：本文件描述的是保留不变的裸机 `main.c`。
> 另外新增了 5 个 FreeRTOS Keil 工程，原有文件不覆盖；旧/新对照、移植要点和参考资料页码见
> [FreeRTOS说明.md](FreeRTOS说明.md)。

一个可以直接在 Keil MDK 里编译、下载、运行的完整小工程。
程序每 2 秒读一次 DHT11，校验通过后通过 USART1 输出一行温湿度，串口参数为
**115200、8 数据位、无校验、1 停止位**。

- 串口输出示例：

  ```
  [DHT11] Temp: 25.6 C, Humidity: 60.3 %RH
  ```

- 读不到传感器时输出：

  ```
  [DHT11] read error: -1
  ```

  `read error: -1` 表示主机释放总线后，没有等到 DHT11 拉低总线的响应信号；
  此时优先检查传感器是否插好、是否供电、引脚顺序是否正确，详见第 7 节。
  DHT11 单总线偶发一次丢包时也会打印这一行，下一周期程序会自动重新读取；
  只有连续、持续出现时才需要排查接线或更换传感器。

本工程已在 Keil（ARMCC V5.05）实测编译通过，`0 Error(s), 0 Warning(s)`，
生成 `Firmware/Guide_DHT11.hex`；并已烧录到本机野火指南者开发板，
接好 DHT11 后在**野火多功能调试助手 v0.2.0** 中实测收到实时温湿度。

---

## 1. 硬件连接（来自 `Doc/野火_指南者原理图_2020-05-06.pdf`）

| 功能 | 网络名 | MCU 引脚 | 说明 |
|------|--------|----------|------|
| DHT11 数据 | `DHT11`/`PE6` | **PE6** | U16 的 2 脚；板上有 R25(4.7K) 上拉到 3V3 |
| DHT11 电源 | `3V3`/`GND` | — | U16：1 脚 VDD(3V3)，3/4 脚 GND |
| 串口 TX | `USART1_TX` | **PA9** | 经 J17 接 CH340 / USB 转串口 |
| 串口 RX | `USART1_RX` | **PA10** | 本程序不需要接收 |

U16（丝印附近标注 `DHT11/DS18B20`）的引脚定义：

| 脚号 | 含义 |
|------|------|
| 1 | VDD（接 3V3） |
| 2 | DATA（接 PE6，4.7K 上拉） |
| 3 | NC / GND（原理图接到 GND，兼容 DS18B20 的 GND） |
| 4 | GND |

> 如果使用 3 脚 DHT11 模块（常见引脚为 VCC、DATA、GND），要让模块的
> **VCC 对齐 U16 的 1 脚**、DATA 对齐 2 脚、GND 对齐 3 脚；不要把 3 脚模块
> 整体错位插到 2、3、4 脚，否则传感器没有供电，程序会一直报
> `read error: -1`。插反（VCC/GND 对调）还可能损坏传感器。
>
> 如果 U16 被 LCD 挡住或没有焊排针，也可以用 **JP4（SPI1）排针的 E6**
> 作为 DATA（它与 PE6 是同一条网络），VCC 用 JP4 的 3V3、GND 用 JP4 的
> GND。注意不要接成 E5、C4 或 C13。模块上的红色 LED 亮只能说明供电正常，
> 不能说明 DATA 线接对或传感器本身正常。

芯片型号：**STM32F103VET6**（512 KB Flash / 64 KB RAM）。
DHT11 由 3.3V 供电，通信在 3.3V 电平下进行（数据手册供电范围 3.3~5.5V）。

---

## 2. 程序行为

1. 上电后先初始化 USART1，打印启动提示。
2. 等待 **2 秒**，让 DHT11 完成上电初始化（数据手册要求至少 2s）。
3. 循环读取：
   - 主机把 PE6 拉低 **20ms** 发送起始信号（手册要求 18~30ms）；
   - 释放总线，等待传感器响应（低 83µs → 高 87µs）；
   - 连续读取 40 位：湿度整数、湿度小数、温度整数、温度小数、校验和；
   - 校验前 4 字节之和（取低 8 位）是否等于第 5 字节；
   - 校验通过才打印温湿度，否则打印错误码；
   - 等待 **2 秒**后再次读取（手册要求采样周期不小于 2s）。

输出时：

- 湿度小数按 0.1 %RH 处理；
- 温度小数字节最高位为符号位，为 1 时输出负温度；
- DHT11 实际读数的小数位通常为 0，所以经常看到 `25.0 C`、`60.0 %RH`
  这样的整数，这是正常的。

> 程序里打开了 STM32 内部上拉作为冗余，即使板上 4.7K 上拉虚焊或接触不良，
> 总线在释放后仍旧能回到高电平。外部 4.7K 上拉仍按数据手册保留。

---

## 3. 目录结构

```
Guide_DHT11_Keil/
├── MDK-ARM/
│   └── Guide_DHT11.uvprojx      Keil 工程（ARM Compiler 5）
├── Startup/
│   └── startup_stm32f103.s      启动文件
├── User/
│   └── main.c                   全部业务代码
├── Firmware/
│   └── Guide_DHT11.hex          已编译好的 HEX，可直接用 mcuisp 烧录
├── Doc/
│   ├── 野火_指南者原理图_2020-05-06.pdf
│   └── DHT11温湿度传感器说明书_奥松电子.pdf
└── README.md
```

整个工程不依赖 ST 标准库、也不依赖 CMSIS 头文件，只操作寄存器，所以不需要
额外拷贝 `stm32f10x.h`、`system_stm32f10x.c`、`core_cm3.h` 等文件。

---

## 4. 在 Keil 里编译

1. 打开 Keil，`Project → Open Project`，选择
   `MDK-ARM/Guide_DHT11.uvprojx`；
2. `Project → Rebuild all target files`（快捷键 F7），应显示
   `0 Error(s), 0 Warning(s)`；
3. 如果提示找不到器件 / 器件包：打开 `Pack Installer`，安装
   **Keil.STM32F1xx_DFP**（STM32F1 系列器件包）后重新打开工程。

> 本机 Keil 是 ARM Compiler 5（AC5），工程按 AC5 配置，直接编译即可。
> 如果你的 Keil 是 5.37 及以上（只带 AC6），打开后在
> `Options for Target → Target → ARM Compiler` 里把编译器改成
> **Arm Compiler 6** 再编译，代码不用改。

### 如果工程文件打不开（极少数情况）

`.uvprojx` 是文本格式，正常 Keil 5 都能直接打开。万一遇到版本差异，可以手动新建：

1. `Project → New uVision Project`，保存到 `MDK-ARM` 目录，器件选
   **STMicroelectronics → STM32F103VE**；
2. 弹出 “Manage Run-Time Environment” 时直接点 `Cancel`；
3. 在左侧 `Target 1` 上右键 `Manage Project Items`，新建组 `Startup`、`User`，
   分别添加 `..\Startup\startup_stm32f103.s` 和 `..\User\main.c`；
4. `Options for Target → Target`：勾选 `Use MicroLIB`；`Output` 页勾选
   `Create HEX File`；
5. `Options for Target → C/C++`：勾选 `C99 Mode`；
6. `Rebuild`（F7）即可。

---

## 5. 下载到开发板

### 方式 A：板载 CH340 串口 + mcuisp

1. 用 USB 线接板子的 **USB 转串口** 口，设备管理器里应出现
   `USB-SERIAL CH340 (COM3)`；
2. 打开野火的 `mcuisp`，Port 选 **COM3**、Baud 选 **115200**；
3. 下载选项选 `DTR 的低电平复位，RTS 高电平进 BootLoader`；
4. 勾选 `校验`、`编程后执行`、`编程前重装文件`；
5. 选择 `Firmware/Guide_DHT11.hex`，点“开始编程(P)”，等提示成功后程序自动运行。

> 本板 CH340 的 DTR/RTS 已经接到 BOOT0/NRST，点击下载会自动复位进
> BootLoader，不需要手动拨 BOOT0 跳帽。

### 方式 B：仿真器（野火 DAP / J-Link）

1. `Options for Target → Debug` 选择你的仿真器；
2. `Options for Target → Utilities → Settings` 确认 `Flash Download` 中已添加
   **STM32F10x High-density Flash** 算法，并勾选 `Reset and Run`；
3. 点 `LOAD`（快捷键 F8）下载。

---

## 6. 在野火多功能调试助手 v0.2.0 中查看

1. 打开 **野火多功能调试助手 v0.2.0**；
2. 在“串口调试功能”页选择：

   | 项目 | 取值 |
   |------|------|
   | 端口 | COM3（以设备管理器为准） |
   | 波特率 | 115200 |
   | 校验位 | None |
   | 数据位 | 8 |
   | 停止位 | 1 |

3. 点击“打开串口”；
4. 接收区应出现类似：

   ```
   [DHT11] USART1 115200 8N1 ready, waiting for sensor...
   [DHT11] Temp: 25.0 C, Humidity: 60.0 %RH
   ```

   本机接上 DHT11 后的实测截图（COM3 / 115200 / None / 8 / 1）：

   ![野火多功能调试助手 v0.2.0 实时读数](Doc/wildfire_assistant_readings.png)

如果看不到任何字符，先确认 mcuisp 已经关闭、串口没有被其他程序占用；
如果一直显示 `read error: -1`，按第 7 节检查接线。

---

## 7. 读不到数据怎么排查

| 现象 | 可能原因 / 处理 |
|------|-----------------|
| 打开串口后完全没输出 | 确认烧的是本工程（`Guide_DHT11.hex`）；确认端口和波特率是 COM3 / 115200；关闭 mcuisp 或其他占用串口的程序 |
| `read error: -1` | 主机释放总线后没等到 DHT11 的响应低电平：传感器没插好、没供电、插错脚位，或传感器已损坏 |
| `read error: -2` / `-3` | 响应低/高电平阶段超时：检查 DATA(PE6) 接线、4.7K 上拉和传感器供电 |
| `read error: -4` / `-5` | 某一位的数据脉宽超时：检查接线干扰、地线接触、供电是否稳定 |
| `read error: -6` | 校验和错误：通常还是接线或信号质量问题，先确认 40 位完整读到 |
| 数值一直是 0 或不变 | DHT11 供电不足、传感器故障，或读到的不是 DHT11 |

针对 `read error: -1` 的具体检查顺序：

1. **看位置**：DHT11 是否插在 U16（丝印 `DHT11/DS18B20`）接口；
   DATA 是否对应 2 脚（PE6）。
2. **看方向**：裸 DHT11 的 1 脚 VCC、2 脚 DATA、3 脚 NC、4 脚 GND；
   3 脚模块要让 VCC 对齐 U16 的 1 脚。插反可能损坏传感器。
3. **看供电**：U16 的 1 脚是否为 3.3V、3/4 脚是否为 GND。
4. **看接触**：排针是否插紧；如果 U16 的排针/上拉电阻没有焊，需要补焊或飞线。
5. **换一个传感器/断电重启**：如果以上都确认仍无响应，换一个 DHT11
   （或 DS18B20 用于验证接口），并重新插拔 USB 给整板断电重启。

---

## 8. 代码要点

> 本节描述的是原版裸机 `User/main.c`（例如 `delay_ms()` 通过 SysTick 轮询实现）。
> FreeRTOS 版本的对应实现、行为差异和编译结果见 [FreeRTOS说明.md](FreeRTOS说明.md)。

- **时钟**：HSE 8MHz 经 PLL ×9 得到 72MHz；如果晶振未起振会自动退回内部
  8MHz，串口波特率和延时会按实际时钟重新计算。
- **USART1**：PA9 复用推挽输出、PA10 浮空输入；`BRR = fPCLK / baud`，
  本工程 APB2 为 72MHz。
- **延时**：毫秒延时用 SysTick 轮询 `COUNTFLAG`；微秒延时/脉宽测量用 DWT
  周期计数 `CYCCNT`（72MHz 时每微秒 72 个周期），不占用中断。
- **DHT11 时序**：起始低电平 20ms；响应低/高电平、数据位低 50µs +
  高 26/70µs 都通过测量高电平宽度区分 0/1；阈值 45µs。
- **校验**：`数据[0]+数据[1]+数据[2]+数据[3]` 的低 8 位必须等于 `数据[4]`，
  校验失败不输出错误温湿度。
- **GPIOE 时钟**：使用 PE6 前必须打开 `RCC_APB2ENR.IOPEEN`。
- **GPIO 配置**：PE6 发送起始信号时用开漏输出拉低，之后切回输入（内部上拉）
  释放总线；外部 4.7K 上拉仍然保留。

---

## 9. FreeRTOS V9.0.0 版本

原版代码和工程全部保留；新增工程与源码如下：

| 功能 | FreeRTOS 工程 | 源码 |
|------|---------------|------|
| DHT11 | `MDK-ARM/FreeRTOS_DHT11.uvprojx` | `User/main_dht11_freertos.c` |
| RGB + 按键 + 串口回显 | `MDK-ARM/FreeRTOS_LED_RGB.uvprojx` | `User/main_led_freertos.c` |
| 两短一长 | `MDK-ARM/FreeRTOS_BEEP_LED.uvprojx` | `User/main_beep_led_freertos.c` |
| 三短三长 | `MDK-ARM/FreeRTOS_3DUAN3CHANG.uvprojx` | `User/main_3duan3chang_freertos.c` |
| 原版 RGB 循环 | `MDK-ARM/FreeRTOS_LED_RGB_ORIGINAL.uvprojx` | `User/main_led_original_freertos.c` |

- 内核：FreeRTOS V9.0.0，Cortex-M3/RVDS 移植，`heap_4.c`，放在 `FreeRTOS/`；
- 调度：FreeRTOS 接管 SysTick/PendSV/SVC，业务逻辑放进任务；
- 通信：DHT11 结果用队列，串口命令用队列，串口 IDLE 回显用二值信号量，
  DHT11 的 2s 采样用软件定时器 + 任务通知；
- 编译结果：五个新工程在 Keil ARMCC V5.05 update 2 下均为
  `0 Error(s), 0 Warning(s)`；
- **串口状态输出：** 五个新版都带串口输出。DHT11 每 2s 打印温湿度；
  `FreeRTOS_LED_RGB.hex` 有启动提示、回显和命令；BEEP/3DUAN 增加了一个
  1s 心跳任务，输出 `running, state=idle/auto-demo/key-pattern`；
  LED_RGB_ORIGINAL 每次切换颜色打印 `[LED_RGB] ...`；
- 用 mcuisp 的“编程后执行”下载后，BootLoader 的跳转可能使 `SCB->VTOR`
  仍指向 BootLoader；共享的 `freertos_bsp.c` 已显式设为 `0x08000000`。
  五个版本的串口输出均已在开发板上验证通过；
- 更完整的旧/新对照、参考手册页码、行为差异和注意事项见
  [FreeRTOS说明.md](FreeRTOS说明.md)。
