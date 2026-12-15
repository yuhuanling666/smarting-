/**
  ******************************************************************************
  * @file    main_led.c
  * @brief   野火 STM32F103 指南者：RGB 三原色/混色演示 + K1/K2 控制
  *
  * 硬件依据（野火_指南者原理图_2020-05-06.pdf）：
  *   - RGB 灯共阳极接 3V3，低电平点亮
  *       LED_R = PB5（R26 = 470R）
  *       LED_G = PB0（R24 = 330R）
  *       LED_B = PB1（R44 = 100R）
  *   - 蜂鸣器 BEEP = PA8，NPN 三极管驱动，高电平响
  *   - K1（KEY1）= PA0，外部 4.7K 下拉，按下为高电平
  *   - K2（KEY2）= PC13，外部 4.7K 下拉，按下为高电平
  *
  * 功能：
  *   1. 上电后 RGB 自动循环：
  *      红 -> 绿 -> 蓝 -> 黄(红+绿) -> 青(绿+蓝) -> 紫(蓝+红) -> 白(三色全亮)
  *      颜色之间无熄灭间隔，白色 1.5s 后直接回到红色。
  *   2. K1 控制 RGB 演示的亮/灭：
  *      按一下全灭（暂停演示），再按一下恢复当前颜色。
  *   3. K2 控制蜂鸣器：
  *      按一下开始间歇响（响 200ms、停 300ms），再按一下停止。
  *   4. USART1（PA9/PA10，经 CH340 到电脑串口，115200 8-N-1）：
  *      每次复位启动后主动发送 Task06 三行提示；并使能 RXNE/IDLE 中断，
  *      连续收到一段数据后只回显最后一个字符。
  *   5. 串口命令：每收到一个字符 '1' 切换一次 LED 亮/灭（同 K1），
  *      每收到一个字符 '0' 切换一次蜂鸣器开/关（同 K2）。
  *
  * 说明：
  *   - 本程序直接操作寄存器，不依赖 ST 标准外设库/CMSIS。
  *   - 启动文件会调用 SystemInit()，这里提供空实现；真正的 72MHz 时钟
  *     配置在 main() 里由 clock_init() 完成。
  *   - LED 颜色变化和按键扫描由 SysTick 10ms 定时中断驱动，主循环不阻塞；
  *     K1/K2 仍然每 10ms 扫描一次，颜色顺序和各颜色持续时间不变。
  ******************************************************************************
  */

#include <stdint.h>

/* ============================== 可调参数 ============================== */

#define SINGLE_ON_MS        1000U   /* 单色（红/绿/蓝）点亮时间，单位 ms       */
#define MIX_ON_MS           1200U   /* 两两混色点亮时间，单位 ms               */
#define WHITE_ON_MS         1500U   /* 一轮最后的白色（三色全亮）时间，单位 ms */

#define KEY_SCAN_MS           10U   /* SysTick 10ms 节拍：按键扫描/LED 计时     */
#define KEY_DEBOUNCE_TICKS     2U   /* 连续 2 次扫描（约 20ms）确认状态稳定     */

#define BEEP_ON_MS           200U   /* K2 打开后每次响的时间，单位 ms          */
#define BEEP_OFF_MS          300U   /* 两次响声之间的停顿时间，单位 ms         */
#define BEEP_ON_TICKS        (BEEP_ON_MS / KEY_SCAN_MS)
#define BEEP_OFF_TICKS       (BEEP_OFF_MS / KEY_SCAN_MS)

#define USART_BAUD           115200UL /* USART1 波特率：115200，8-N-1            */

/* ============================== 引脚定义 ============================== */

#define LED_R_PIN             5U    /* PB5，红色，低电平点亮                   */
#define LED_G_PIN             0U    /* PB0，绿色，低电平点亮                   */
#define LED_B_PIN             1U    /* PB1，蓝色，低电平点亮                   */

#define BEEP_PIN              8U    /* PA8，蜂鸣器，高电平响                   */
#define KEY1_PIN              0U    /* PA0，K1，按下为高电平                   */
#define KEY2_PIN             13U    /* PC13，K2，按下为高电平                  */

#define LED_R                 (1UL << LED_R_PIN)
#define LED_G                 (1UL << LED_G_PIN)
#define LED_B                 (1UL << LED_B_PIN)
#define LED_ALL               (LED_R | LED_G | LED_B)

#define BEEP_MASK             (1UL << BEEP_PIN)
#define KEY1_MASK             (1UL << KEY1_PIN)
#define KEY2_MASK             (1UL << KEY2_PIN)

/* ============================ 寄存器定义 ============================== */

#define PERIPH_BASE           0x40000000UL
#define APB2PERIPH_BASE       (PERIPH_BASE + 0x10000UL)
#define AHBPERIPH_BASE        (PERIPH_BASE + 0x20000UL)

#define GPIOA_BASE            (APB2PERIPH_BASE + 0x0800UL)
#define GPIOB_BASE            (APB2PERIPH_BASE + 0x0C00UL)
#define GPIOC_BASE            (APB2PERIPH_BASE + 0x1000UL)
#define USART1_BASE           (APB2PERIPH_BASE + 0x3800UL)
#define RCC_BASE              (AHBPERIPH_BASE + 0x1000UL)
#define FLASH_R_BASE          (AHBPERIPH_BASE + 0x2000UL)
#define SYSTICK_BASE          0xE000E010UL

/* NVIC 中断使能寄存器 1：USART1 中断号 37，对应 bit5 */
#define NVIC_ISER1            (*(volatile uint32_t *)(0xE000E100UL + 0x04UL))

typedef struct {
    volatile uint32_t CRL;
    volatile uint32_t CRH;
    volatile uint32_t IDR;
    volatile uint32_t ODR;
    volatile uint32_t BSRR;
    volatile uint32_t BRR;
    volatile uint32_t LCKR;
} GPIO_TypeDef;

typedef struct {
    volatile uint32_t CR;
    volatile uint32_t CFGR;
    volatile uint32_t CIR;
    volatile uint32_t APB2RSTR;
    volatile uint32_t APB1RSTR;
    volatile uint32_t AHBENR;
    volatile uint32_t APB2ENR;
    volatile uint32_t APB1ENR;
    volatile uint32_t BDCR;
    volatile uint32_t CSR;
} RCC_TypeDef;

typedef struct {
    volatile uint32_t ACR;
} FLASH_TypeDef;

typedef struct {
    volatile uint32_t CTRL;
    volatile uint32_t LOAD;
    volatile uint32_t VAL;
    volatile uint32_t CALIB;
} SysTick_Type;

typedef struct {
    volatile uint32_t SR;
    volatile uint32_t DR;
    volatile uint32_t BRR;
    volatile uint32_t CR1;
    volatile uint32_t CR2;
    volatile uint32_t CR3;
    volatile uint32_t GTPR;
} USART_TypeDef;

#define GPIOA                 ((GPIO_TypeDef *)GPIOA_BASE)
#define GPIOB                 ((GPIO_TypeDef *)GPIOB_BASE)
#define GPIOC                 ((GPIO_TypeDef *)GPIOC_BASE)
#define RCC                   ((RCC_TypeDef *)RCC_BASE)
#define FLASH                 ((FLASH_TypeDef *)FLASH_R_BASE)
#define SYSTICK               ((SysTick_Type *)SYSTICK_BASE)
#define USART1                ((USART_TypeDef *)USART1_BASE)

/* RCC_CR */
#define RCC_CR_HSEON          (1UL << 16)
#define RCC_CR_HSERDY         (1UL << 17)
#define RCC_CR_PLLON          (1UL << 24)
#define RCC_CR_PLLRDY         (1UL << 25)

/* RCC_CFGR */
#define RCC_CFGR_SW               (3UL << 0)
#define RCC_CFGR_SW_PLL           (2UL << 0)
#define RCC_CFGR_SWS              (3UL << 2)
#define RCC_CFGR_SWS_PLL          (2UL << 2)
#define RCC_CFGR_PPRE1            (7UL << 8)
#define RCC_CFGR_PPRE1_DIV2       (4UL << 8)
#define RCC_CFGR_PLLSRC           (1UL << 16)
#define RCC_CFGR_PLLMULL          (0xFUL << 18)
#define RCC_CFGR_PLLMULL9         (7UL << 18)

/* RCC_APB2ENR */
#define RCC_APB2ENR_IOPAEN        (1UL << 2)
#define RCC_APB2ENR_IOPBEN        (1UL << 3)
#define RCC_APB2ENR_IOPCEN        (1UL << 4)
#define RCC_APB2ENR_USART1EN      (1UL << 14)

/* FLASH_ACR */
#define FLASH_ACR_PRFTBE          (1UL << 4)
#define FLASH_ACR_LATENCY_2       (2UL << 0)

/* SysTick */
#define SYSTICK_CTRL_CLKSOURCE    (1UL << 2)
#define SYSTICK_CTRL_TICKINT      (1UL << 1)
#define SYSTICK_CTRL_ENABLE       (1UL << 0)
#define SYSTICK_CTRL_COUNTFLAG    (1UL << 16)

/* USART1 */
#define USART_SR_PE               (1UL << 0)
#define USART_SR_FE               (1UL << 1)
#define USART_SR_NE               (1UL << 2)
#define USART_SR_ORE              (1UL << 3)
#define USART_SR_IDLE             (1UL << 4)
#define USART_SR_RXNE             (1UL << 5)
#define USART_SR_TXE              (1UL << 7)
#define USART_CR1_RE              (1UL << 2)
#define USART_CR1_TE              (1UL << 3)
#define USART_CR1_IDLEIE          (1UL << 4)
#define USART_CR1_RXNEIE          (1UL << 5)
#define USART_CR1_UE              (1UL << 13)
#define USART_SR_ERRORS           (USART_SR_PE | USART_SR_FE | USART_SR_NE | USART_SR_ORE)

/* ============================== 全局变量 ============================== */

static uint32_t g_sysclk_hz = 8000000UL;

static volatile uint8_t  g_led_enabled = 1U;   /* 1 = RGB 演示点亮，0 = 全灭暂停 */
static volatile uint32_t g_led_mask = 0U;      /* 当前阶段应显示的颜色          */
static volatile uint8_t  g_led_seq_index = 0U; /* 当前颜色在序列中的位置        */
static volatile uint8_t  g_led_ticks_left = 0U;/* 当前颜色剩余 10ms 节拍数      */
static uint8_t  g_buzzer_on = 0U;      /* K2 总开关：1 = 间歇响，0 = 关闭        */
static uint8_t  g_beep_on_phase = 0U;  /* 当前相位：1 = 响，0 = 停                */
static uint16_t g_beep_ticks = 0U;     /* 当前相位剩余的 10ms 节拍数              */

static uint8_t  g_key1_prev = 0U;     /* K1 上一次原始电平                     */
static uint8_t  g_key1_count = 0U;    /* K1 稳定计数                           */
static uint8_t  g_key2_prev = 0U;     /* K2 上一次原始电平                     */
static uint8_t  g_key2_count = 0U;    /* K2 稳定计数                           */

static volatile uint8_t  g_usart_last_byte = 0U;  /* 连续收到的一串数据中的最后一个字节 */
static volatile uint8_t  g_usart_have_last = 0U;  /* 1 = 还有未回显的最后一个字节 */
static volatile uint8_t  g_usart_cmd_led = 0U;    /* 串口收到字符 '1' 的待处理切换请求 */
static volatile uint8_t  g_usart_cmd_beep = 0U;   /* 串口收到字符 '0' 的待处理切换请求 */

/* ============================== 基础功能 ============================== */

/**
  * @brief  启动文件调用的空实现，真正时钟配置在 clock_init() 中完成
  */
void SystemInit(void)
{
}

/**
  * @brief  配置系统时钟：HSE 8MHz 经 PLL 9 倍频到 72MHz
  * @note   如果外部晶振没有起振，则保持 HSI 8MHz，程序不会卡死
  */
static void clock_init(void)
{
    uint32_t timeout;

    /* 1. 启动外部 8MHz 晶振并等待稳定 */
    RCC->CR |= RCC_CR_HSEON;
    timeout = 0x00050000UL;
    while (((RCC->CR & RCC_CR_HSERDY) == 0UL) && (timeout != 0UL)) {
        timeout--;
    }

    if ((RCC->CR & RCC_CR_HSERDY) == 0UL) {
        g_sysclk_hz = 8000000UL;
        return;
    }

    /* 2. 72MHz 下 Flash 需要 2 个等待周期，并打开预取 */
    FLASH->ACR = FLASH_ACR_PRFTBE | FLASH_ACR_LATENCY_2;

    /* 3. PLL 时钟源选 HSE，9 倍频：8MHz x 9 = 72MHz */
    RCC->CFGR &= ~(RCC_CFGR_PLLSRC | RCC_CFGR_PLLMULL | RCC_CFGR_PPRE1);
    RCC->CFGR |= (RCC_CFGR_PLLSRC | RCC_CFGR_PLLMULL9 | RCC_CFGR_PPRE1_DIV2);

    RCC->CR |= RCC_CR_PLLON;
    while ((RCC->CR & RCC_CR_PLLRDY) == 0UL) {
    }

    /* 4. 系统时钟切换到 PLL，并等待切换完成 */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) {
    }

    g_sysclk_hz = 72000000UL;
}

/**
  * @brief  把一个 GPIO 引脚配置为通用推挽输出（2MHz）
  * @param  port GPIOA / GPIOB / GPIOC
  * @param  pin  引脚号 0~15
  */
static void gpio_config_output(GPIO_TypeDef *port, uint32_t pin)
{
    volatile uint32_t *cr;
    uint32_t shift;

    cr = (pin < 8UL) ? &port->CRL : &port->CRH;
    shift = (pin & 0x07UL) * 4UL;

    /* MODE=10（输出 2MHz），CNF=00（通用推挽） */
    *cr = (*cr & ~(0xFUL << shift)) | (0x2UL << shift);
}

/**
  * @brief  把一个 GPIO 引脚配置为下拉输入
  * @param  port GPIOA / GPIOB / GPIOC
  * @param  pin  引脚号 0~15
  * @note   K1/K2 外部已有 4.7K 下拉，这里再用内部下拉兜底；按下为高电平
  */
static void gpio_config_input_pulldown(GPIO_TypeDef *port, uint32_t pin)
{
    volatile uint32_t *cr;
    uint32_t shift;

    cr = (pin < 8UL) ? &port->CRL : &port->CRH;
    shift = (pin & 0x07UL) * 4UL;

    /* MODE=00（输入），CNF=10（上下拉） */
    *cr = (*cr & ~(0xFUL << shift)) | (0x8UL << shift);

    /* ODR=0 选择下拉 */
    port->ODR &= ~(1UL << pin);
}

/* ============================== LED 控制 ============================== */

/**
  * @brief  初始化 PB0/PB1/PB5 为推挽输出，并让三个灯全灭
  */
static void led_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;

    /* 先把输出数据寄存器置 1，配置成输出的瞬间不会误亮 */
    GPIOB->BSRR = LED_ALL;

    gpio_config_output(GPIOB, LED_R_PIN);
    gpio_config_output(GPIOB, LED_G_PIN);
    gpio_config_output(GPIOB, LED_B_PIN);

    /* 共阳极：输出高电平 = 灭 */
    GPIOB->BSRR = LED_ALL;
    g_led_mask = 0U;
}

/**
  * @brief  设置哪些灯亮
  * @param  on_mask 需要点亮的灯位掩码，例如 LED_R | LED_G
  * @note   共阳极低电平点亮：BSRR 高 16 位写 1 输出低（亮），
  *         低 16 位写 1 输出高（灭），一次写入可同时更新三路。
  */
static void led_set(uint32_t on_mask)
{
    uint32_t on_bits;
    uint32_t off_bits;

    on_bits  = on_mask & LED_ALL;
    off_bits = (~on_mask) & LED_ALL;

    GPIOB->BSRR = (on_bits << 16) | off_bits;
}

/**
  * @brief  按当前 K1 状态刷新 LED：暂停时全灭，恢复时显示当前颜色
  */
static void led_refresh(void)
{
    if (g_led_enabled != 0U) {
        led_set(g_led_mask);
    } else {
        led_set(0UL);
    }
}

/**
  * @brief  K1 或串口命令 '1'：切换 RGB 演示的亮/灭
  */
static void led_user_toggle(void)
{
    g_led_enabled = (g_led_enabled != 0U) ? 0U : 1U;
    led_refresh();
}

#define LED_SEQ_COUNT         7U

/* 与原来一致的循环顺序：红、绿、蓝、黄、青、紫、白 */
static const uint32_t g_led_seq_masks[LED_SEQ_COUNT] =
{
    LED_R,
    LED_G,
    LED_B,
    LED_R | LED_G,
    LED_G | LED_B,
    LED_B | LED_R,
    LED_ALL
};

/* 每个阶段持续的 10ms 节拍数（1.0s=100、1.2s=120、1.5s=150） */
static const uint8_t g_led_seq_ticks[LED_SEQ_COUNT] =
{
    (uint8_t)(SINGLE_ON_MS / KEY_SCAN_MS),
    (uint8_t)(SINGLE_ON_MS / KEY_SCAN_MS),
    (uint8_t)(SINGLE_ON_MS / KEY_SCAN_MS),
    (uint8_t)(MIX_ON_MS / KEY_SCAN_MS),
    (uint8_t)(MIX_ON_MS / KEY_SCAN_MS),
    (uint8_t)(MIX_ON_MS / KEY_SCAN_MS),
    (uint8_t)(WHITE_ON_MS / KEY_SCAN_MS)
};

/**
  * @brief  初始化 LED 序列，从红色开始（在主循环启动 SysTick 前调用）
  */
static void led_sequence_init(void)
{
    g_led_seq_index = 0U;
    g_led_mask = g_led_seq_masks[0];
    g_led_ticks_left = g_led_seq_ticks[0];
    led_refresh();
}

/**
  * @brief  LED 序列 10ms 节拍：倒计时结束就切到下一种颜色
  * @note   在 SysTick 中断里调用；K1 暂停显示时只更新当前颜色，不点亮
  */
static void led_sequence_tick(void)
{
    if (g_led_ticks_left > 0U) {
        g_led_ticks_left--;
    }

    if (g_led_ticks_left == 0U) {
        g_led_seq_index++;
        if (g_led_seq_index >= LED_SEQ_COUNT) {
            g_led_seq_index = 0U;
        }

        g_led_mask = g_led_seq_masks[g_led_seq_index];
        g_led_ticks_left = g_led_seq_ticks[g_led_seq_index];
        led_refresh();
    }
}

/* ============================= 蜂鸣器控制 ============================= */

/**
  * @brief  初始化蜂鸣器 PA8 为推挽输出，默认关闭
  */
static void buzzer_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;

    GPIOA->BRR = BEEP_MASK;
    gpio_config_output(GPIOA, BEEP_PIN);
    GPIOA->BRR = BEEP_MASK;

    g_buzzer_on = 0U;
}

/**
  * @brief  蜂鸣器开/关
  * @param  on 1 = 响，0 = 不响
  */
static void buzzer_set(uint8_t on)
{
    if (on != 0U) {
        GPIOA->BSRR = BEEP_MASK;   /* PA8 高电平，NPN 导通，蜂鸣器响 */
    } else {
        GPIOA->BRR = BEEP_MASK;    /* PA8 低电平，蜂鸣器停 */
    }
}

/**
  * @brief  切换蜂鸣器间歇响/停，K2 和串口命令 '0' 共用
  */
static void buzzer_user_toggle(void)
{
    if (g_buzzer_on == 0U) {
        /* 打开：从“响”开始 */
        g_buzzer_on = 1U;
        g_beep_on_phase = 1U;
        g_beep_ticks = BEEP_ON_TICKS;
        buzzer_set(1U);
    } else {
        /* 关闭：立即停止 */
        g_buzzer_on = 0U;
        g_beep_on_phase = 0U;
        g_beep_ticks = 0U;
        buzzer_set(0U);
    }
}

/* ================================ 按键 ================================ */

/**
  * @brief  初始化 K1(PA0)、K2(PC13) 为下拉输入
  */
static void keys_init(void)
{
    RCC->APB2ENR |= (RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPCEN);

    gpio_config_input_pulldown(GPIOA, KEY1_PIN);
    gpio_config_input_pulldown(GPIOC, KEY2_PIN);

    g_key1_prev  = 0U;
    g_key1_count = KEY_DEBOUNCE_TICKS;
    g_key2_prev  = 0U;
    g_key2_count = KEY_DEBOUNCE_TICKS;
}

/**
  * @brief  读取 K1：PA0 为高表示按下
  */
static uint8_t key1_is_pressed(void)
{
    return ((GPIOA->IDR & KEY1_MASK) != 0UL) ? 1U : 0U;
}

/**
  * @brief  读取 K2：PC13 为高表示按下
  */
static uint8_t key2_is_pressed(void)
{
    return ((GPIOC->IDR & KEY2_MASK) != 0UL) ? 1U : 0U;
}

/**
  * @brief  按键消抖，返回“刚按下”事件
  * @param  raw    本次原始电平
  * @param  prev   上一次原始电平
  * @param  count  稳定计数
  * @retval 1 = 检测到一次新的按下，0 = 无事件
  */
static uint8_t key_update(uint8_t raw, uint8_t *prev, uint8_t *count)
{
    if (raw != *prev) {
        *prev = raw;
        *count = 0U;
        return 0U;
    }

    if (*count < KEY_DEBOUNCE_TICKS) {
        (*count)++;
        if ((*count == KEY_DEBOUNCE_TICKS) && (raw != 0U)) {
            return 1U;
        }
    }

    return 0U;
}

/**
  * @brief  扫描两个按键并执行动作，每 10ms 调用一次
  */
static void key_tick(void)
{
    /* 串口命令：每收到一个 '1' 就切换一次 LED，'0' 切换一次蜂鸣器 */
    if (g_usart_cmd_led != 0U) {
        g_usart_cmd_led = 0U;
        led_user_toggle();
    }

    if (g_usart_cmd_beep != 0U) {
        g_usart_cmd_beep = 0U;
        buzzer_user_toggle();
    }

    if (key_update(key1_is_pressed(), &g_key1_prev, &g_key1_count) != 0U) {
        /* K1：RGB 演示 亮/灭 切换 */
        led_user_toggle();
    }

    if (key_update(key2_is_pressed(), &g_key2_prev, &g_key2_count) != 0U) {
        /* K2：蜂鸣器 间歇响/停 切换 */
        buzzer_user_toggle();
    }

    /* K2 打开时，每 10ms 推进一次“响—停”节奏 */
    if (g_buzzer_on != 0U) {
        if (g_beep_ticks > 0U) {
            g_beep_ticks--;
        }

        if (g_beep_ticks == 0U) {
            g_beep_on_phase = (g_beep_on_phase != 0U) ? 0U : 1U;
            buzzer_set(g_beep_on_phase);

            g_beep_ticks = (g_beep_on_phase != 0U)
                         ? BEEP_ON_TICKS
                         : BEEP_OFF_TICKS;
        }
    }
}

/* ============================== SysTick =============================== */

/**
  * @brief  配置 SysTick 为 10ms 周期中断，作为 LED 和按键的唯一时基
  */
static void systick_init(void)
{
    SYSTICK->LOAD = (g_sysclk_hz / (1000UL / KEY_SCAN_MS)) - 1UL;
    SYSTICK->VAL  = 0UL;
    SYSTICK->CTRL = (SYSTICK_CTRL_CLKSOURCE | SYSTICK_CTRL_TICKINT | SYSTICK_CTRL_ENABLE);
}

/**
  * @brief  SysTick 中断：每 10ms 扫描一次按键，并推进一次 LED 颜色计时
  */
void SysTick_Handler(void)
{
    key_tick();
    led_sequence_tick();
}

/* ================================ 串口 ================================ */

/* 与参考图一致的三行启动提示 */
static const char g_usart_banner[] =
    "Task06 USART1 RXNE interrupt echo\r\n"
    "Baud 115200 8-N-1, type a char, MCU echoes it back.\r\n"
    "KEY1 toggles LED, KEY2 toggles BEEP (task6 kept).\r\n";

/**
  * @brief  通过 USART1 发送一个字节（轮询等待 TXE）
  */
static void usart1_send_byte(uint8_t data)
{
    while ((USART1->SR & USART_SR_TXE) == 0UL) {
    }
    USART1->DR = data;
}

/**
  * @brief  发送以 '\0' 结尾的字符串
  */
static void usart1_send_string(const char *text)
{
    while (*text != '\0') {
        usart1_send_byte((uint8_t)*text);
        text++;
    }
}

/**
  * @brief  初始化 USART1：PA9=TX、PA10=RX，115200 8-N-1
  * @note   USART1 的时钟来自 APB2；HSE 起振失败时回退到 8MHz 也能正确算出 BRR
  */
static void usart1_init(void)
{
    RCC->APB2ENR |= (RCC_APB2ENR_IOPAEN | RCC_APB2ENR_USART1EN);

    /* PA9：复用推挽输出 50MHz；PA10：浮空输入 */
    GPIOA->CRH = (GPIOA->CRH & ~((0xFUL << 4) | (0xFUL << 8)))
               | (0xBUL << 4) | (0x4UL << 8);

    USART1->CR1 = 0UL;
    USART1->CR2 = 0UL;
    USART1->CR3 = 0UL;
    USART1->BRR = (g_sysclk_hz + (USART_BAUD / 2UL)) / USART_BAUD;

    /* 先打开发送/接收和 USART，复位提示发完后再打开接收/空闲中断 */
    USART1->CR1 = (USART_CR1_UE | USART_CR1_TE | USART_CR1_RE);

    /* 使能 USART1 中断（IRQ37，位于 NVIC ISER1 的 bit5） */
    NVIC_ISER1 |= (1UL << (37UL - 32UL));

    g_usart_last_byte = 0U;
    g_usart_have_last = 0U;

    usart1_send_string(g_usart_banner);
    USART1->CR1 |= (USART_CR1_RXNEIE | USART_CR1_IDLEIE);
}

/**
  * @brief  USART1 接收/空闲中断：一整段数据发完后，只回显最后一个字节
  * @note   收到每个字节只更新 g_usart_last_byte，不立即回显；
  *         检测到串口空闲（IDLE，一段连续数据结束）后，才把最后一个字节发回。
  */
void USART1_IRQHandler(void)
{
    uint32_t sr = USART1->SR;
    uint8_t rx_byte = 0U;
    uint8_t has_rx = 0U;

    if ((sr & USART_SR_RXNE) != 0UL) {
        rx_byte = (uint8_t)(USART1->DR & 0xFFUL);
        has_rx = 1U;

        /* 串口命令：'1' 切换 LED，'0' 切换蜂鸣器。
           这里只翻转待处理标志，由 SysTick 里的 key_tick() 统一执行，
           避免在串口中断里和按键/LED 状态机同时改同一批变量。 */
        if (rx_byte == (uint8_t)'1') {
            g_usart_cmd_led ^= 1U;
        } else if (rx_byte == (uint8_t)'0') {
            g_usart_cmd_beep ^= 1U;
        }
    }

    if ((sr & USART_SR_IDLE) != 0UL) {
        /* 没有新字节时，按“先读 SR 再读 DR”的顺序清除 IDLE 标志；
           若上面已经读过 DR 且同时有 IDLE，标志也已经清掉。 */
        if (has_rx == 0U) {
            (void)USART1->SR;
            (void)USART1->DR;
        }

        if (has_rx != 0U) {
            g_usart_last_byte = rx_byte;
            g_usart_have_last = 1U;
        }

        if (g_usart_have_last != 0U) {
            uint8_t echo_byte = g_usart_last_byte;
            g_usart_have_last = 0U;
            usart1_send_byte(echo_byte);
        }

        return;
    }

    if (has_rx != 0U) {
        g_usart_last_byte = rx_byte;
        g_usart_have_last = 1U;
        return;
    }

    if ((sr & USART_SR_ERRORS) != 0UL) {
        /* 先读 SR 再读 DR，清除 ORE/NE/FE/PE 标志 */
        (void)USART1->SR;
        (void)USART1->DR;
    }
}

/* ================================ 主函数 ============================== */

int main(void)
{
    clock_init();
    led_init();
    buzzer_init();
    keys_init();
    usart1_init();

    led_sequence_init();
    systick_init();

    for (;;) {
        /* LED 颜色变化和 K1/K2 扫描都在 SysTick_Handler 中断里完成 */
    }
}
