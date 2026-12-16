# FreeRTOS V9.0.0 版本说明

本工程原来全部是裸机程序：主循环 + SysTick 轮询延时 + 中断里直接处理业务。
现在**保留原版代码和原 Keil 工程不变**，另外增加一套 FreeRTOS V9.0.0 版本。

> 原版文件：`User/main.c`、`User/main_led.c`、`User/main_led_original.c`、`User/likai.c`、
> `User/3duan3chang.c` 以及 `MDK-ARM/Guide_DHT11.uvprojx`、`LED_RGB.uvprojx`、
> `Guide_BEEP_LED.uvprojx`、`LED_RGB_original.uvprojx` 均未修改。
> 新版本是独立的源码、工程和 HEX，可以与旧版对照。

---

## 1. 新增了哪些内容

### 1.1 FreeRTOS 内核

使用官方 **FreeRTOS V9.0.0** 内核，Cortex-M3/RVDS(ARMCC) 移植：

```text
FreeRTOS/
├── Source/
│   ├── tasks.c                 ← 任务与调度
│   ├── queue.c                 ← 队列、信号量、互斥量
│   ├── list.c                  ← 内核链表
│   ├── timers.c                ← 软件定时器
│   ├── include/                ← FreeRTOS.h、task.h、queue.h ...
│   └── portable/
│       ├── RVDS/ARM_CM3/
│       │   ├── port.c          ← Cortex-M3 移植（SVC/PendSV/SysTick）
│       │   └── portmacro.h
│       └── MemMang/
│           └── heap_4.c        ← 动态内存分配方案
├── License/license.txt
└── readme-V9.0.0.txt
```

Keil 工程中实际编译的是 `tasks.c`、`queue.c`、`list.c`、`timers.c`、`port.c`、`heap_4.c`。
`croutine.c`、`event_groups.c` 放在目录里备查，但没有加入工程（本方案不使用协程和事件组）。

### 1.2 新增用户文件

| 文件 | 作用 |
|------|------|
| `User/FreeRTOSConfig.h` | FreeRTOS 裁剪配置：调度策略、tick 频率、堆大小、中断优先级、三个内核异常入口映射 |
| `User/freertos_bsp.c/.h` | 原裸机工程里的时钟、GPIO、USART1、DWT 初始化；不再配置 SysTick；提供 NVIC 辅助函数和 FreeRTOS 钩子 |
| `User/main_dht11_freertos.c` | DHT11 + 串口，FreeRTOS 版本 |
| `User/main_led_freertos.c` | RGB + K1/K2 + 串口回显，FreeRTOS 版本 |
| `User/main_beep_led_freertos.c` | 蜂鸣器 + LED“两短一长”，FreeRTOS 版本 |
| `User/main_3duan3chang_freertos.c` | 蜂鸣器 + LED“三短三长”，FreeRTOS 版本 |
| `User/main_led_original_freertos.c` | 原版 RGB 循环，FreeRTOS 版本 |
| `MDK-ARM/FreeRTOS_DHT11.uvprojx` | DHT11 的新 Keil 工程 |
| `MDK-ARM/FreeRTOS_LED_RGB.uvprojx` | RGB/按键/串口回显的新 Keil 工程 |
| `MDK-ARM/FreeRTOS_BEEP_LED.uvprojx` | 两短一长的新 Keil 工程 |
| `MDK-ARM/FreeRTOS_3DUAN3CHANG.uvprojx` | 三短三长的新 Keil 工程 |
| `MDK-ARM/FreeRTOS_LED_RGB_ORIGINAL.uvprojx` | 原版 RGB 循环的新 Keil 工程 |

五个新工程各自使用独立的 `Objects_FreeRTOS_*`、`Listings_FreeRTOS_*` 输出目录，不会覆盖旧工程。

---

## 2. 旧裸机写法 → FreeRTOS 写法

| 旧工程原来使用的东西 | FreeRTOS 版本中改成 | 主要依据（参考资料） |
|----------------------|---------------------|----------------------|
| 主循环 + `delay_ms()` 用 SysTick 轮询 `COUNTFLAG` | 任务 + `vTaskDelay()` / `vTaskDelayUntil()`，等待期间让出 CPU | FreeRTOS Reference Manual V9.0.0 §2.9（p.46）、§2.10（p.48）；Mastering the FreeRTOS Real Time Kernel 第 3 章（书内 p.44 起，3.7 节延时相关 p.64–74） |
| `SysTick_Handler()` 里直接写 LED 状态机和按键扫描 | FreeRTOS 的 Cortex-M3 移植使用 SysTick 产生系统 tick；业务逻辑搬到 10ms 周期的 UI 任务，用 `vTaskDelayUntil()` 定时 | Using the FreeRTOS Real Time Kernel – Cortex-M3 Edition 指出内核使用 SysTick/PendSV/SVC（书内 p.5）；FreeRTOS Reference Manual §2.31（p.145）；STM32F10xxx Cortex-M3 programming manual §4.5 SysTick（p.148–152） |
| 中断里修改全局标志 `g_usart_cmd_led/beep`，再由 SysTick 轮询处理 | 中断用 `xQueueSendFromISR()` 把命令字符送入 FreeRTOS 队列，UI 任务用 `xQueueReceive()` 取出处理 | FreeRTOS Reference Manual §3.3（p.160）、§3.22（p.197）；Using the FreeRTOS Real Time Kernel 第 2 章 Queue Management（书内 p.55 起） |
| DHT11 主循环里用 `delay_ms(2000)` 轮询 | 软件定时器 2s 到期后，用任务通知唤醒 DHT11 任务；DHT11 任务读取后把结果放入队列 | FreeRTOS Reference Manual §5.3（p.257）、§5.11（p.288）、§2.18（p.113）、§2.21（p.121）；Mastering the FreeRTOS Real Time Kernel 第 5 章（书内 p.147 起） |
| 串口中断里直接发送回显字符 | 中断里只释放二值信号量，串口任务 `xSemaphoreTake()` 后发送；即“中断只做简短工作，把耗时处理延期到任务” | FreeRTOS Reference Manual §4.2（p.210）、§4.14（p.236）、§4.16（p.242）；Using the FreeRTOS Real Time Kernel 第 3 章 Interrupt Management（书内 p.81–110） |
| DHT11 结果直接打印 | DHT11 任务 `xQueueSend()`，串口任务 `xQueueReceive()`，跨任务传结构体 | FreeRTOS Reference Manual §3.22（p.197）、§3.16（p.184）；Using the FreeRTOS Real Time Kernel 2.3 节“Using Queues to Transfer Compound Types”（书内 p.71） |
| 原工程没有内核对象，也不使用动态内存 | `heap_4.c` + `configTOTAL_HEAP_SIZE = 17 KB`，任务/栈/队列/定时器由内核从堆中分配 | Mastering the FreeRTOS Real Time Kernel 第 2 章 Heap_4（书内 p.32）；FreeRTOS Reference Manual 第 7 章（p.321 起） |
| 裸机没有内核异常处理 | 使用官方 `port.c` 的 `vPortSVCHandler`、`xPortPendSVHandler`、`xPortSysTickHandler` | Using the FreeRTOS Real Time Kernel 的 Cortex-M3 移植说明（内核占用 SVC/PendSV/SysTick，书内 p.5）；FreeRTOSConfig.h 中把这三个入口映射到原 startup 文件的分向量名 |

### 2.1 各新工程的 FreeRTOS 对象

| Keil 工程 | 应用源码 | 使用的 FreeRTOS 对象 | 主要行为 |
|-----------|----------|----------------------|----------|
| FreeRTOS_DHT11 | `main_dht11_freertos.c` | 2 个任务、1 个队列、1 个软件定时器、任务通知、临界区 | 上电 2s 后每 2s 读一次 DHT11，串口输出；读失败输出错误码 |
| FreeRTOS_LED_RGB | `main_led_freertos.c` | 2 个任务、1 个队列、1 个二值信号量、USART1 中断 | RGB 循环；K1 暂停/恢复，K2 间歇蜂鸣；串口回显最后一个字节，`1`/`0` 控制；启动提示保留 |
| FreeRTOS_BEEP_LED | `main_beep_led_freertos.c` | 2 个任务（应用 + 状态心跳）、USART1 状态输出 | 上电自动播放“两短一长 × 3”；按 K1 再次播放；每 1s 输出 `[BEEP_LED] running, state=...` |
| FreeRTOS_3DUAN3CHANG | `main_3duan3chang_freertos.c` | 2 个任务（应用 + 状态心跳）、USART1 状态输出 | 上电自动播放“三短三长 × 3”；按 K1 再次播放；每 1s 输出 `[3DUAN3CHANG] running, state=...` |
| FreeRTOS_LED_RGB_ORIGINAL | `main_led_original_freertos.c` | 1 个任务、USART1 颜色输出 | 与原版相同的红/绿/蓝/黄/青/紫/白循环；每次换色输出 `[LED_RGB] RED/GREEN/...` |

---

## 3. 移植要点

### 3.1 内核接管 SysTick、PendSV、SVC

旧版程序自己写 `SysTick_Handler()` 并配置 `SysTick->LOAD/VAL/CTRL`。
FreeRTOS 的 Cortex-M3 移植要求使用 SysTick 产生系统 tick、PendSV 做任务切换、SVC 启动第一个任务，
这些中断不能再被应用程序占用（Using the FreeRTOS Real Time Kernel，书内第 5 页）。

本工程没有改 `Startup/startup_stm32f103.s`，而是在 `User/FreeRTOSConfig.h` 中做了入口映射：

```c
#define vPortSVCHandler      SVC_Handler
#define xPortPendSVHandler   PendSV_Handler
#define xPortSysTickHandler  SysTick_Handler
```

启动文件里的 `SVC_Handler`、`PendSV_Handler`、`SysTick_Handler` 是弱符号，
`port.c` 编译后提供同名强符号，链接时自动覆盖。重新编译后查看
`Listings_FreeRTOS_*/` 的 `.map` 文件，可以看到这些处理函数来自 `port.o`；
旧版 startup 文件不需要改动。

### 3.2 任务和延时

- 原 `while(1)` 中的阻塞延时改成 `vTaskDelay()`；
- 需要固定周期的 10ms UI 任务使用 `vTaskDelayUntil()`，对应旧版 SysTick 固定 10ms 节拍；
- `vTaskDelay()` 是“至少等待指定 tick 数”，实际间隔可能因为中断、调度而略长，这是 RTOS 与裸机忙等的一个区别；
- `configTICK_RATE_HZ = 1000`，即 1 tick = 1ms，`pdMS_TO_TICKS()` 可把毫秒换算为 tick。

### 3.3 中断优先级

本工程使用 STM32F103 的 4 位中断优先级。配置为：

- `configPRIO_BITS = 4`
- `configLIBRARY_LOWEST_INTERRUPT_PRIORITY = 15`（内核 tick/PendSV 使用最低优先级）
- `configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY = 11`
- `configKERNEL_INTERRUPT_PRIORITY = 255`
- `configMAX_SYSCALL_INTERRUPT_PRIORITY = 191`（11 << 4）

USART1 中断优先级通过 NVIC_IPR 设为 **11**（`bsp_nvic_set_priority(BSP_USART1_IRQn, 11)`），
这样 USART1 中断才允许调用 `xQueueSendFromISR()`、`xSemaphoreGiveFromISR()` 等 `...FromISR()` API。
这与 Using the FreeRTOS Real Time Kernel 第 3 章“Interrupt Management”以及
STM32F10xxx Cortex-M3 programming manual §2.3.6、§4.3.7 的说明一致。

优先级分组由 `bsp_nvic_priority_group_4()` 设为 4 位抢占优先级、0 位子优先级（AIRCR.PRIGROUP=0），
保证 FreeRTOS 的 Cortex-M3 移植检查能够通过。

### 3.4 FreeRTOSConfig.h 的要点

| 配置 | 值 | 说明 |
|------|----|------|
| `configUSE_PREEMPTION` | 1 | 抢占式调度 |
| `configTICK_RATE_HZ` | 1000 | 1ms tick |
| `configMAX_PRIORITIES` | 5 | 任务优先级 0~4 |
| `configMINIMAL_STACK_SIZE` | 128 words | 空闲任务最小栈 |
| `configTOTAL_HEAP_SIZE` | 17 KB | heap_4 内存池 |
| `configUSE_TIMERS` | 1 | DHT11 的 2s 采样使用软件定时器 |
| `configCHECK_FOR_STACK_OVERFLOW` | 2 | 栈溢出检查 |
| `configUSE_MALLOC_FAILED_HOOK` | 1 | 堆分配失败检查 |
| `configASSERT()` | 调用 `vApplicationAssertFailed()` | 配置/中断优先级错误时停住，便于调试 |
| `INCLUDE_vTaskDelay` / `INCLUDE_vTaskDelayUntil` | 1 | 允许使用延时 API |

`configCPU_CLOCK_HZ` 在本次实现中引用运行期变量 `g_sysclk_hz`。
这样保留了旧版“HSE 起振失败则退回内部 8MHz”的行为：时钟初始化完成后，
FreeRTOS 移植层会按实际系统频率计算 SysTick 重装值，而不是强行按 72MHz 配置。

### 3.5 DHT11 的时序

DHT11 的数据位用 26µs/70µs 高电平区分 0/1，复位响应和起始信号也在微秒/毫秒级。
FreeRTOS 的 tick 是 1ms，无法直接用来测量这些脉宽，所以：

- 起始信号 20ms 的低电平改用 `vTaskDelay(pdMS_TO_TICKS(20))`；
- 响应信号和 40 位数据的读取放在 `taskENTER_CRITICAL()` / `taskEXIT_CRITICAL()` 临界区中，
  用 DWT->CYCCNT 保持原有的微秒级测量；
- 临界区大约持续 4~5ms，期间 SysTick 为低优先级中断，会被临界区屏蔽，因此每读一次
  FreeRTOS 的 tick 计数可能少计几个 tick；这会使实际采样周期变成约 2.005s，
  仍然满足 DHT11 要求的“两次采样之间至少 2s”；
- DWT 不属于 STM32F10xxx Cortex-M3 programming manual 的内容（该手册明确不覆盖调试组件），
  DWT 微秒计时是原工程已有做法，这里保留它与 FreeRTOS 的 SysTick 分开使用；
- 若以后把采样周期改得很小，需要重新评估临界区造成的 tick 损失。

### 3.6 堆和栈

- 使用 `heap_4.c`，总堆 17KB；
- 各任务栈大小在应用文件顶部定义：DHT11/串口、UI/串口、两短一长、三短三长任务为 256 words，LED 原版任务 192 words；
- 启动文件的 1KB 主栈保持不变，任务栈由 FreeRTOS 堆提供；
- 配置了栈溢出检查、堆分配失败钩子和 `configASSERT()`，出错时进入
  `vApplicationStackOverflowHook()` / `vApplicationMallocFailedHook()` / `vApplicationAssertFailed()`，
  在调试器里可以直接停在断点处查看。

### 3.7 与原版一致的地方

- DHT11 输出格式和错误码 `-1` ~ `-6` 保持一致；
- DHT11 引脚 PE6、USART1 PA9/PA10、波特率 115200 8N1 保持一致；
- RGB 颜色顺序、各颜色持续时间、K1/K2 按键功能与消抖时间、蜂鸣器 200ms/300ms 节奏保持；
- LED 任务每 10ms 推进一次状态机，K1 在下一个 10ms tick 生效，与原版 SysTick 节拍的行为一致；
- 串口启动提示、回显最后一个字节、`'1'`/`'0'` 命令保持；
- “两短一长”“三短三长”的节奏和按键逻辑保持；
- 原 `LED_RGB_original` 的颜色循环保持。

### 3.8 BootLoader 跳转后向量表问题（实测发现的关键修复）

用 mcuisp V0.993 的“编程后执行”通过串口 BootLoader 下载后，最初验证
`FreeRTOS_DHT11` 时串口没有任何输出；同一块板、同一个 COM3 下烧录原版
`Guide_DHT11.hex` 却能正常打印。两者关键区别是：

- 原版 DHT11 程序只用轮询，不使用中断；
- FreeRTOS 启动第一个任务要经过 SVC，任务切换用 PendSV，1ms tick 用 SysTick，
  这些异常必须在自己的向量表中找到 FreeRTOS 的入口。

如果 BootLoader 通过 Go 命令直接跳到 0x08000000，而 `SCB->VTOR` 还停留在
BootLoader 的值上，SVC/PendSV/SysTick 就会取到错误入口，表现为程序不运行或
串口没有输出。修复方法是在 `bsp_clock_init()` 最开始显式写入：

```c
SCB_VTOR = 0x08000000UL;
```

这样无论程序是硬件复位还是通过 BootLoader 跳转启动，异常都从应用自己的
Flash 向量表取。该修复已包含在共享的 `freertos_bsp.c` 中；重新编译后，
`FreeRTOS_DHT11` 和 `FreeRTOS_LED_RGB` 均已在开发板上验证通过。
参考 STM32F10xxx Cortex-M3 programming manual 4.4.3 节 SCB_VTOR（第 133 页）。

---

## 4. 编译

用 Keil MDK 打开新工程，例如：

```text
E:\we\gongcheng\Demo_Code\MDK-ARM\FreeRTOS_DHT11.uvprojx
```

按 F7（Rebuild）即可。五个新工程都已在 Keil ARMCC V5.05 update 2 下实际编译通过，
均为 **0 Error(s), 0 Warning(s)**：

| 工程 | Code | RO-data | RW-data | ZI-data | 结果 |
|------|------|---------|---------|---------|------|
| FreeRTOS_DHT11 | 10136 | 336 | 132 | 18652 | 0 error, 0 warning |
| FreeRTOS_LED_RGB | 10116 | 512 | 148 | 18652 | 0 error, 0 warning |
| FreeRTOS_BEEP_LED | 9240 | 336 | 124 | 18652 | 0 error, 0 warning |
| FreeRTOS_3DUAN3CHANG | 9248 | 336 | 124 | 18652 | 0 error, 0 warning |
| FreeRTOS_LED_RGB_ORIGINAL | 8808 | 336 | 120 | 18656 | 0 error, 0 warning |

编译生成的 HEX 已复制到 `Firmware/`：

```text
Firmware/FreeRTOS_DHT11.hex
Firmware/FreeRTOS_LED_RGB.hex
Firmware/FreeRTOS_BEEP_LED.hex
Firmware/FreeRTOS_3DUAN3CHANG.hex
Firmware/FreeRTOS_LED_RGB_ORIGINAL.hex
```

烧录参数与旧版相同：CH340 对应 COM 口、115200、mcuisp 选 DTR 低电平复位/RTS 高电平进 BootLoader。
DHT11 使用 DHT11 + USART1 的版本；LED/按键/串口回显使用 `FreeRTOS_LED_RGB.hex`。

**五个新版现在都带串口状态输出：**

- `FreeRTOS_DHT11.hex`：每 2s 输出温湿度；
- `FreeRTOS_LED_RGB.hex`：上电打印三行启动提示，之后回显最后一个字节，`1`/`0` 命令控制 LED/蜂鸣器；
- `FreeRTOS_BEEP_LED.hex` / `FreeRTOS_3DUAN3CHANG.hex`：上电提示 + 每 1s 心跳
  `[工程名] running, state=idle/auto-demo/key-pattern`；
- `FreeRTOS_LED_RGB_ORIGINAL.hex`：每换一种颜色输出一行 `[LED_RGB] RED/GREEN/...`。

启动提示只在上电/复位时发一次；读数、心跳和颜色行会持续刷新。
烧录前需要先在野火助手里点“关闭串口”，否则 mcuisp 会提示 COM3 被占用。

### 4.1 硬件实测结果（2026-12-16）

测试环境：野火 STM32F103 指南者开发板，板载 CH340 为 COM3，串口参数
115200、8 数据位、无校验、1 停止位；下载工具为 mcuisp V0.993。

| 工程 | 实测内容 | 结果 |
|------|----------|------|
| FreeRTOS_DHT11 | 烧录后串口收到 `[DHT11] Temp: ... C, Humidity: ... %RH`，每 2s 一行 | 通过 |
| FreeRTOS_LED_RGB | 烧录后从串口发送 `123456`，接收到最后一个字符 `6`；验证 USART1 中断、命令队列、二值信号量、串口任务 | 通过 |
| FreeRTOS_BEEP_LED | 串口收到 `[BEEP_LED] running, state=auto-demo`，数秒后变为 `state=idle`，每 1s 一行 | 通过 |
| FreeRTOS_3DUAN3CHANG | 串口收到 `[3DUAN3CHANG] running, state=auto-demo`，随后变为 `state=idle` | 通过 |
| FreeRTOS_LED_RGB_ORIGINAL | 串口持续收到 `[LED_RGB] BLUE/YELLOW/CYAN/MAGENTA/...` 颜色行 | 通过 |

注意：五个新版现在都带串口状态输出；启动提示只在第一次上电/复位时发一次，
若先打开串口再复位就能看到。BEEP/3DUAN 每 1s 的心跳会在整个运行期间持续输出，
LED_RGB_ORIGINAL 每次颜色切换也会持续输出。

实测时野火多功能调试助手 V0.2.0 中的内容（COM3、115200、8-N-1）：

![FreeRTOS_DHT11 串口实测](Doc/FreeRTOS_DHT11_assistant.png)

`FreeRTOS_LED_RGB_ORIGINAL.hex` 新增的颜色状态输出示例：

![FreeRTOS_LED_RGB_ORIGINAL 串口颜色状态](Doc/FreeRTOS_LED_RGB_original_serial.png)

`FreeRTOS_BEEP_LED.hex`（两短一长）的心跳输出示例；按下 K1 后状态会变为
`key-pattern`，上电自动演示期间为 `auto-demo`：

![FreeRTOS_BEEP_LED 心跳状态](Doc/FreeRTOS_BEEP_LED_serial.png)

---

## 5. 旧版与新版对照（文件清单）

| 功能 | 旧版（未改动） | 新版 |
|------|----------------|------|
| DHT11 | `User/main.c`，`MDK-ARM/Guide_DHT11.uvprojx` | `User/main_dht11_freertos.c`，`MDK-ARM/FreeRTOS_DHT11.uvprojx` |
| RGB + K1/K2 + 串口 | `User/main_led.c`，`MDK-ARM/LED_RGB.uvprojx` | `User/main_led_freertos.c`，`MDK-ARM/FreeRTOS_LED_RGB.uvprojx` |
| 两短一长 | `User/likai.c`，`MDK-ARM/Guide_BEEP_LED.uvprojx` | `User/main_beep_led_freertos.c`，`MDK-ARM/FreeRTOS_BEEP_LED.uvprojx` |
| 三短三长 | `User/3duan3chang.c`（原无独立工程） | `User/main_3duan3chang_freertos.c`，`MDK-ARM/FreeRTOS_3DUAN3CHANG.uvprojx` |
| 原版 RGB | `User/main_led_original.c`，`MDK-ARM/LED_RGB_original.uvprojx` | `User/main_led_original_freertos.c`，`MDK-ARM/FreeRTOS_LED_RGB_ORIGINAL.uvprojx` |

---

## 6. 参考资料索引

### 6.1 FreeRTOS Reference Manual V9.0.0

| 内容 | 页码 |
|------|------|
| 2.6 `xTaskCreate()` | p.32 |
| 2.9 `vTaskDelay()` | p.46 |
| 2.10 `vTaskDelayUntil()` | p.48 |
| 2.14 `taskENTER_CRITICAL()` | p.56 |
| 2.18 `xTaskNotifyGive()` | p.113 |
| 2.19 `vTaskNotifyGiveFromISR()` | p.116 |
| 2.21 `ulTaskNotifyTake()` | p.121 |
| 2.31 `vTaskStartScheduler()` | p.145 |
| 3.3 `xQueueCreate()` | p.160 |
| 3.16 `xQueueReceive()` | p.184 |
| 3.22 `xQueueSend()` / `xQueueSendToBack()` | p.197 |
| 3.23 `xQueueSendFromISR()` | p.200 |
| 4.2 `xSemaphoreCreateBinary()` | p.210 |
| 4.14 `xSemaphoreGiveFromISR()` | p.236 |
| 4.16 `xSemaphoreTake()` | p.242 |
| 5.3 `xTimerCreate()` | p.257 |
| 5.11 `xTimerStart()` | p.288 |
| 第 7 章 Kernel Configuration（含 `FreeRTOSConfig.h`） | p.321 起（7.1 在 p.322） |

### 6.2 Mastering the FreeRTOS Real Time Kernel

| 内容 | 页码 |
|------|------|
| 第 2 章 Heap Memory Management；Heap_4 | p.25 起；p.32 |
| 第 3 章 Task Management；任务延时相关 3.7 节 | p.44 起；p.64–74 |
| 第 4 章 Queue Management | p.101 起 |
| 第 5 章 Software Timer Management | p.147 起 |
| 第 9 章 Task Notifications | p.293 起 |
| 11.2 节 `configASSERT()` | p.330 |
| 12.3 节 Stack Overflow | p.359 |

### 6.3 Using the FreeRTOS Real Time Kernel – Cortex-M3 Edition

| 内容 | 书内页码 |
|------|----------|
| 内核使用 SysTick、PendSV、SVC | p.5 |
| 第 1 章 Task Management；`xTaskCreate()` | p.9 起；p.13 |
| 第 2 章 Queue Management；`xQueueCreate()` | p.55 起；p.60 |
| 第 3 章 Interrupt Management；二进制信号量 | p.81 起；p.84–90 |
| 第 3 章 3.4 节 在 ISR 中使用队列 | p.103 |
| 第 3 章 3.5 节 Interrupt Nesting | p.110 起 |
| 第 4 章 Resource Management；临界区 | p.115 起；p.120 |
| 第 6 章 6.2 节 Stack Overflow | p.149 |

> 注意：这本 Cortex-M3 Edition 版本较早（Version 1.3.2, 2010），书中的
> `vSemaphoreCreateBinary()` 是旧 API；本工程按 V9.0.0 Reference Manual 使用
> `xSemaphoreCreateBinary()`，两者作用相同。

### 6.4 STM32F10xxx Cortex-M3 programming manual（PM0056）

| 内容 | 页码 |
|------|------|
| 2.3.6 Interrupt priority grouping | p.38 |
| 4.3.2 NVIC Interrupt set-enable registers (NVIC_ISERx) | p.121 |
| 4.3.7 Interrupt priority registers (NVIC_IPRx) | p.126 |
| 4.4.3 Vector table offset register (SCB_VTOR) | p.133 |
| 4.4.4 Application interrupt and reset control register (SCB_AIRCR) | p.134 |
| 4.5 SysTick timer (STK) | p.148–152 |

PM0056 主要描述 Cortex-M3 内核和内核外设（NVIC、SCB、SysTick/MPU 等），
**不包含** GPIO、USART、定时器等片上外设，也不包含 DWT 等调试组件。
因此本工程中的 GPIO/USART1/DWT 寄存器定义沿用原工程；新版本真正替换的是
系统节拍、任务调度、任务间通信和中断上半部/下半部的组织方式。
