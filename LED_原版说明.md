# 原版 LED（无 K1/K2）

> **FreeRTOS V9.0.0 版本：** `MDK-ARM/FreeRTOS_LED_RGB_ORIGINAL.uvprojx` /
> `User/main_led_original_freertos.c`。原版文件保持不变；旧/新对照见
> [FreeRTOS说明.md](FreeRTOS说明.md)。

这是**加入 K1/K2 控制之前**的原始 LED 程序，已原样保留，当前 K1/K2 版本没有被覆盖。

---

## 1. 原版行为

上电后自动循环，不需要按任何键：

```text
红 1.0s -> 绿 1.0s -> 蓝 1.0s
-> 黄(红+绿) 1.2s -> 青(绿+蓝) 1.2s -> 紫(蓝+红) 1.2s
-> 白(三色全亮) 1.5s -> 回到红色
```

- 颜色之间没有熄灭间隔；
- 没有按键控制；
- 没有蜂鸣器控制。

---

## 2. 原版文件

| 内容 | 路径 |
|------|------|
| 原版源码 | `User\main_led_original.c` |
| 原版 Keil 工程 | `MDK-ARM\LED_RGB_original.uvprojx` |
| 原版 HEX | `Firmware\LED_RGB_original.hex` |
| 原版编译输出 | `MDK-ARM\Objects_original\LED_RGB_original.hex` |

原版工程使用独立的 `Objects_original`、`Listings_original` 输出目录，不会覆盖 K1/K2 版本的编译结果。

编译结果：

```text
Code=596  RO-data=336  RW-data=4  ZI-data=1028
0 Error(s), 0 Warning(s)
```

原版 HEX 的 SHA256：

```text
447A4BAA71A568427614CE879DA347F4F
885B958F7D9BE37FA3AD3F5CB000C19
```

---

## 3. 两个版本对照

| 版本 | 源码 | Keil 工程 | HEX | 功能 |
|------|------|-----------|-----|------|
| 原版 | `User\main_led_original.c` | `MDK-ARM\LED_RGB_original.uvprojx` | `Firmware\LED_RGB_original.hex` | 只有 RGB 循环，无按键、无蜂鸣器 |
| K1/K2 版 | `User\main_led.c` | `MDK-ARM\LED_RGB.uvprojx` | `Firmware\LED_RGB.hex` | RGB 循环 + K1 控制 LED + K2 控制蜂鸣器 |

两个版本各自独立编译、互不覆盖。当前 Keil 默认打开的是 K1/K2 版工程。

---

## 4. 烧录原版

用 mcuisp 烧录时，把文件选择为：

```text
E:\we\gongcheng\Demo_Code\Firmware\LED_RGB_original.hex
```

其他设置不变：CH340 对应的 COM 口、115200、DTR 低电平复位/RTS 高电平进 BootLoader。
