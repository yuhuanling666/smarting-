# 野火 F103 指南者：蜂鸣器 + LED “两短一长”响 3 次

一个可以直接在 Keil MDK 里编译、下载、运行的完整小工程。
蜂鸣器和红色 LED 同步做 **“短—短—长”** 提示，整组重复 **3 次**：

- **上电（复位）后自动演示一遍**；
- 之后进入待机，**每按一次 K1（PA0）就再播放一遍**“两短一长 × 3”。

> 已在本机 Keil（ARMCC V5.05）实测编译通过：`0 Error(s), 0 Warning(s)`，
> Code=892 B / RO-data=336 B / RW-data=4 B / ZI-data=1028 B，并生成 `.hex`。

---

## 1. 运行效果

| 阶段 | 声响 / 灯光 | 时长 |
|------|-------------|------|
| 第 1 短 | 响 + 亮 | 200 ms |
| 间隔 | 停 + 灭 | 200 ms |
| 第 2 短 | 响 + 亮 | 200 ms |
| 间隔 | 停 + 灭 | 200 ms |
| 1 长 | 响 + 亮 | 700 ms |
| 组间停顿 | 停 + 灭 | 1200 ms |

上面为一组，**连续 3 组**，总时长约 8.1 秒。

> 上电后先静默 300 ms，方便听清第一声。播放过程中按 K1 不响应，等这一遍播完再按。
> 只想要“按键才响”，把 `AUTO_DEMO_ON_BOOT` 改成 `0`。

---

## 2. 引脚依据（来自 `野火_指南者原理图_2020-05-06.pdf`）

| 功能 | 网络名 | MCU 引脚 | 有效电平 | 原理图依据 |
|------|--------|----------|----------|------------|
| 蜂鸣器 | `BEEP` | **PA8** | **高电平响** | 3V3 → 有源蜂鸣器 BEEP1 → NPN 三极管 Q4 集电极，PA8 经 1K 电阻驱动基极，发射极接地 |
| 按键 K1 | `KEY1` | **PA0** | **按下为高** | PA0 —R7(1K)— 节点；节点经 R4(4.7K) 下拉到 GND、经 C6(0.1µF) 到 3V3；按下 K1 把节点接到 3V3，所以**空闲为低、按下为高** |
| 红色 LED | `LED_R` | **PB5** | **低电平亮** | RGB 灯共阳极接 3V3，PB5 经 R26(470R) 接红灯阴极 |
| 绿色 LED | `LED_G` | PB0 | 低电平亮 | 经 R24(330R) |
| 蓝色 LED | `LED_B` | PB1 | 低电平亮 | 经 R44(100R) |

芯片型号：**STM32F103VET6**（512 KB Flash / 64 KB RAM，LQFP100）。

---

## 3. 目录结构

```
gongcheng\                          （工程文件都直接放在这里）
├── MDK-ARM\
│   └── Guide_BEEP_LED.uvprojx       Keil 工程（ARM Compiler 5 / AC5）
├── Startup\
│   └── startup_stm32f103.s          启动文件：76 项向量表（16 内核异常 + 60 中断）
├── User\
│   └── likai.c                       全部业务代码
├── Firmware\
│   └── Guide_BEEP_LED.hex           已编译好的 HEX，可直接用 mcuisp 串口烧录
├── Doc\
│   └── 野火_指南者原理图_2020-05-06.pdf
├── Demo_Code\                       你原来的工程（与本工程无关，未改动）
├── .vscode\                         VS Code 配置（编译任务、C/C++ 提示、编码）
└── README.md
```

整个工程**不依赖 ST 标准库、也不依赖 CMSIS 头文件**，只操作寄存器，
所以不需要额外拷贝 `stm32f10x.h`、`system_stm32f10x.c`、`core_cm3.h` 等文件。

---

## 4. 在 Keil 里编译

1. 打开 Keil，`Project → Open Project`，选择 **MDK-ARM** 目录下的 `Guide_BEEP_LED.uvprojx`；
2. `Project → Rebuild all target files`（快捷键 F7），应显示 `0 Error(s), 0 Warning(s)`；
3. 如果提示找不到器件 / 器件包：
   打开 `Pack Installer`，安装 **Keil.STM32F1xx_DFP**（STM32F1 系列器件包）后重新打开工程。

> 本机 Keil 是 ARM Compiler 5（AC5），工程按 AC5 配置，直接编译即可。
> 如果你的 Keil 是 5.37 及以上（只带 AC6），打开后在 `Options for Target → Target → ARM Compiler`
> 里把编译器改成 **Arm Compiler 6** 再编译，代码不用改。

### 如果工程文件打不开（极少数情况）

工程文件是文本格式的 `.uvprojx`，正常情况下 Keil 5 都能直接打开。万一你的 Keil 版本较特殊、提示工程格式错误，可以 1 分钟手动建一个，效果完全一样：

1. `Project → New uVision Project`，保存到 `MDK-ARM` 目录，器件选 **STMicroelectronics → STM32F103VE**；
2. 弹出 “Manage Run-Time Environment” 时直接点 `Cancel`（本工程不需要 RTE 组件）；
3. 在左侧 `Target 1` 上右键 `Manage Project Items`，新建两个组 `Startup`、`User`，
   分别添加 `..\Startup\startup_stm32f103.s` 和 `..\User\likai.c`；
4. `Options for Target → Target`：勾选 `Use MicroLIB`；`Output` 页勾选 `Create HEX File`；
5. `Options for Target → C/C++`：勾选 `C99 Mode`；
6. `Rebuild`（F7）即可。

---

## 5. 用 VS Code 打开（可选）

这个文件夹已经带好了 .vscode 配置，可以直接用 VS Code 打开：

1. VS Code → 文件 → 打开文件夹，选择 E:\we\gongcheng\fengming（或在资源管理器里右键该文件夹 → **通过 Code 打开**）；
2. 首次打开会提示安装推荐插件（C/C++、ARM 汇编语法），点安装即可；
3. 打开 User\likai.c 就有语法高亮、跳转和静态检查，Startup\startup_stm32f103.s 会按 ARM 汇编高亮；
4. 想编译：按 Ctrl+Shift+B，运行 **Keil 编译（Build）** 任务——它实际调用本机的 E:\we\UV4\UV4.exe 批处理编译，日志在 MDK-ARM\build.log，也可以运行 **查看编译日志** 任务直接看结果。

> VS Code 只负责编辑和调用编译；下载仍用 mcuisp（COM3 + 115200 + Firmware\Guide_BEEP_LED.hex）。

## 6. 下载到开发板

1. `Options for Target → Debug`：选择你的仿真器（野火 DAP 选 **CMSIS-DAP Debugger**，J-Link 选 **J-LINK / J-TRACE Cortex**）。
2. `Options for Target → Utilities → Settings`：确认 `Flash Download` 中已添加 **STM32F10x High-density Flash** 算法，并勾选 `Reset and Run`。
3. 点 `LOAD`（快捷键 F8）下载，下载完自动复位运行。

没有仿真器时，也可以用板载 CH340 串口下载（本机已实测成功）：

1. 用 USB 线接板子的 **USB转串口** 口，设备管理器里会出现 `USB-SERIAL CH340 (COM3)`；
2. 打开野火的 `mcuisp`，Port 选 **COM3**、Baud 选 **115200**、勾选 `DTR低电平复位，RTS高电平进BootLoader`；
3. 选 `Firmware\Guide_BEEP_LED.hex`，点“开始编程”，几秒后提示成功，程序自动运行。

> 这块板子的 CH340 DTR/RTS 已经接到 BOOT0/NRST，所以点击下载会自动复位进 BootLoader，不需要手动拨 BOOT0 跳帽。

---

## 7. 想改效果，只改 `likai.c` 开头这几行

```c
#define LED_R_PIN        5U      /* PB5：红色 LED，低电平点亮 */
#define BEEP_PIN         8U      /* PA8：蜂鸣器，高电平响     */
#define KEY_PIN          0U      /* PA0：K1 按键，按下为高    */
#define BEEP_ENABLE      1       /* 1=声光同步；0=只闪灯、不出声 */
#define AUTO_DEMO_ON_BOOT 1      /* 1=上电先自动响一遍；0=只等 K1 */

#define SHORT_ON_MS      200U    /* 短响时长 */
#define SHORT_OFF_MS     200U    /* 短响间隔 */
#define LONG_ON_MS       700U    /* 长响时长 */
#define GROUP_OFF_MS     1200U   /* 两组之间停顿 */
#define REPEAT_COUNT     3U      /* 重复次数 */
```

- **只想要灯闪、不要声音**：`BEEP_ENABLE` 改成 `0`。
- **想换颜色**：把 `LED_R_PIN` 改成 `0`（绿）或 `1`（蓝）。
- **不想上电自动响、只按键触发**：`AUTO_DEMO_ON_BOOT` 改成 `0`。

---

## 8. 没有现象时怎么排查

| 现象 | 排查方向 |
|------|----------|
| 按 K1 完全没反应，灯也不闪 | 程序没跑起来：下载后按一下板上复位键，或勾选 `Reset and Run`；确认烧的是本工程、不是 `Demo_Code` 那个 |
| 上电响过，之后按 K1 没反应 | 旧版把 K1 当成「内部上拉、按下为低」，实际电路是「4.7K 下拉、按下接 3V3」，所以永远读不到变化；本版改成下拉输入 + 判高，重新编译下载即可 |
| 灯不亮、也没声音 | 程序是否真的下载成功（`Reset and Run`、按一下复位键）；工程是否选错编译器版本 |
| 有声音但灯不亮 | 确认 `LED_R_PIN` 是 5；板子确实是“指南者”；LED 为低电平点亮，PB5 输出 0 才亮 |
| 灯闪但没声音 | `BEEP_ENABLE` 是否为 1；蜂鸣器是有源的，PA8 高电平才响；确认 J20–J21 蜂鸣器跳帽没被拔掉 |
| 按 K1 没反应 | 原理图上 K1 接 PA0，按下为**高电平**（4.7K 下拉、按键接 3V3）；确认按的是丝印 `K1`，且程序用的是下拉输入、按下判高 |
| 编译报 `armasm` 找不到 | Keil 安装不完整，重装 MDK 或在 `Project → Manage → Project Items` 里确认启动文件用的是 ARM 汇编器 |
| 提示器件包缺失 | Pack Installer 安装 `Keil.STM32F1xx_DFP` |

---

## 9. 代码要点（方便对照学习）

- **时钟**：HSE 8 MHz 经 PLL ×9 得到 72 MHz；若晶振未起振会自动退回内部 HSI 8 MHz，程序不会“卡死”。
- **延时**：SysTick 轮询 `COUNTFLAG` 做 1 ms 基准，不占用中断，延时精度与主频无关。
- **LED**：`GPIOB->BRR` 置低点亮，`GPIOB->BSRR` 置高熄灭。
- **蜂鸣器**：`GPIOA->BSRR` 置高响，`GPIOA->BRR` 置低停。
- **按键**：PA0 配成下拉输入（外部 4.7K 下拉），读到 **1** 再延时 20 ms 复核，确认按下后才播放，并等松手，避免连发。
- **启动文件**：自带 `__Vectors` 向量表并放在 Flash 起始地址（Keil 自动生成的分散加载文件会把 `RESET` 段放在最前面）。

## 10. 用 Git 管理 / 推到 GitHub

这个目录已经是一个 Git 仓库（已完成首次提交）。Demo_Code/ 是你原来的独立仓库，已在 .gitignore 里排除，不会混进来；Objects/、Listings/、*.uvguix 等编译产物和 .zip 也不会入库。

常用命令（在 E:\we\gongcheng\fengming 下打开终端）：

`ash
git status              # 看改了什么
git add -A              # 全部加入暂存区
git commit -m "说明"    # 提交
git push                # 推到 GitHub（配好远程之后）
`

第一次推送到 GitHub：

1. 在 GitHub 网页新建一个**空仓库**（不要勾选 Add README / .gitignore / license）；
2. 在本目录执行：

`ash
git remote add origin https://github.com/<你的用户名>/<仓库名>.git
git branch -M main
git push -u origin main
`

3. 弹出登录窗口时按提示授权，Windows 凭据管理器会记住，之后直接 git push 即可。

> 也可以在 VS Code 左侧「源代码管理」面板里点提交 / 同步，效果一样。
