/**
  ******************************************************************************
  * @file    likai.c
  * @brief   野火 STM32F103 指南者：蜂鸣器 + LED 做“两短一长”提示，重复 3 次
  * @note    硬件依据（野火_指南者原理图_2020-05-06.pdf）：
  *            - 蜂鸣器 BEEP 接 PA8，PA8 输出高电平蜂鸣器响（有源蜂鸣器，NPN 三极管驱动）
  *            - RGB 灯 LED_R 接 PB5、LED_G 接 PB0、LED_B 接 PB1，共阳极接 3V3，低电平点亮
  *            - 按键 K1（KEY1）接 PA0：R4(4.7K) 下拉到 GND，按下时 K1 把节点接 3V3，
  *              经 R7(1K) 到 PA0，所以“按下 = 高电平、松开 = 低电平”
  *          本程序不依赖 ST 标准库/CMSIS，直接操作寄存器，Keil 里只加 likai.c 和启动文件即可编译。
  ******************************************************************************
  */

#include <stdint.h>

/* 启动文件（ST 标准 startup）会调用 SystemInit()，这里给空实现；真正的 72MHz 时钟配置在 main() 里的 clock_init() 完成 */
 void SystemInit(void)
{
}

/* ============================ 用户可调参数 ============================ */

#define LED_R_PIN        5U      /* PB5：红色 LED，低电平点亮                       */
#define BEEP_PIN         8U      /* PA8：蜂鸣器，高电平响                           */
#define KEY_PIN          0U      /* PA0：K1 按键，按下为高电平（4.7K 下拉）         */
#define BEEP_ENABLE      1       /* 1=蜂鸣器和 LED 同步；0=只要 LED 闪，不出声       */
#define AUTO_DEMO_ON_BOOT 1      /* 1=上电先自动响一遍；0=上电不响，只等按 K1        */

#define SHORT_ON_MS      200U    /* 短响/短亮的持续时间                             */
#define SHORT_OFF_MS     200U    /* 两声短响之间的间隔                              */
#define LONG_ON_MS       700U    /* 长响/长亮的持续时间（明显比短的长）             */
#define GROUP_OFF_MS     1200U   /* 一组（两短一长）结束后的停顿                    */
#define REPEAT_COUNT     3U      /* 整组重复次数：两短一长 × 3                      */
#define KEY_DEBOUNCE_MS  20U     /* 按键消抖时间                                    */

/* ============================ 寄存器定义 ============================ */

#define PERIPH_BASE      0x40000000UL
#define APB2PERIPH_BASE  (PERIPH_BASE + 0x10000UL)
#define AHBPERIPH_BASE   (PERIPH_BASE + 0x20000UL)

#define GPIOA_BASE       (APB2PERIPH_BASE + 0x0800UL)
#define GPIOB_BASE       (APB2PERIPH_BASE + 0x0C00UL)
#define RCC_BASE         (AHBPERIPH_BASE + 0x1000UL)
#define FLASH_R_BASE     (AHBPERIPH_BASE + 0x2000UL)
#define SYSTICK_BASE     0xE000E010UL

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

#define GPIOA            ((GPIO_TypeDef *)GPIOA_BASE)
#define GPIOB            ((GPIO_TypeDef *)GPIOB_BASE)
#define RCC              ((RCC_TypeDef *)RCC_BASE)
#define FLASH            ((FLASH_TypeDef *)FLASH_R_BASE)
#define SYSTICK          ((SysTick_Type *)SYSTICK_BASE)

/* RCC_CR */
#define RCC_CR_HSEON     (1UL << 16)
#define RCC_CR_HSERDY    (1UL << 17)
#define RCC_CR_PLLON     (1UL << 24)
#define RCC_CR_PLLRDY    (1UL << 25)

/* RCC_CFGR */
#define RCC_CFGR_SW          (3UL << 0)
#define RCC_CFGR_SW_PLL      (2UL << 0)
#define RCC_CFGR_SWS         (3UL << 2)
#define RCC_CFGR_SWS_PLL     (2UL << 2)
#define RCC_CFGR_HPRE        (0xFUL << 4)
#define RCC_CFGR_PPRE1       (0x7UL << 8)
#define RCC_CFGR_PPRE1_DIV2  (4UL << 8)
#define RCC_CFGR_PPRE2       (0x7UL << 11)
#define RCC_CFGR_PLLSRC      (1UL << 16)
#define RCC_CFGR_PLLMULL     (0xFUL << 18)
#define RCC_CFGR_PLLMULL9    (7UL << 18)

/* RCC_APB2ENR */
#define RCC_APB2ENR_IOPAEN   (1UL << 2)
#define RCC_APB2ENR_IOPBEN   (1UL << 3)

/* FLASH_ACR */
#define FLASH_ACR_PRFTBE     (1UL << 4)

/* SysTick */
#define SYSTICK_CTRL_CLKSOURCE  (1UL << 2)
#define SYSTICK_CTRL_ENABLE     (1UL << 0)
#define SYSTICK_CTRL_COUNTFLAG  (1UL << 16)

/* ============================ 全局变量 ============================ */

static uint32_t g_sysclk_hz = 8000000UL;   /* 系统时钟频率，供 SysTick 计算 1ms 使用 */

/* ============================ 底层驱动 ============================ */

/**
  * @brief  把系统时钟切到 HSE 8MHz 经 PLL 倍频的 72MHz；
  *         如果外部晶振没起振，就保持复位后的 HSI 8MHz，程序照样能跑。
  */
static void clock_init(void)
{
    uint32_t timeout;

    /* 1. 打开外部高速晶振 HSE，等待起振 */
    RCC->CR |= RCC_CR_HSEON;
    timeout = 0x00050000UL;
    while (((RCC->CR & RCC_CR_HSERDY) == 0UL) && (timeout != 0UL)) {
        timeout--;
    }
    if ((RCC->CR & RCC_CR_HSERDY) == 0UL) {
        g_sysclk_hz = 8000000UL;            /* 晶振异常：退回内部 8MHz */
        return;
    }

    /* 2. 72MHz 需要 2 个 Flash 等待周期，并打开预取 */
    FLASH->ACR = FLASH_ACR_PRFTBE | 0x02UL;

    /* 3. PLL 输入选 HSE，9 倍频：8MHz × 9 = 72MHz */
    RCC->CFGR &= ~(RCC_CFGR_PLLMULL | RCC_CFGR_PLLSRC);
    RCC->CFGR |= (RCC_CFGR_PLLMULL9 | RCC_CFGR_PLLSRC);
    RCC->CR |= RCC_CR_PLLON;
    while ((RCC->CR & RCC_CR_PLLRDY) == 0UL) {
    }

    /* 4. AHB 不分频(72M)，APB2 不分频(72M)，APB1 二分频(36M) */
    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);
    RCC->CFGR |= RCC_CFGR_PPRE1_DIV2;

    /* 5. 系统时钟切换到 PLL，并等待切换完成 */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) {
    }

    g_sysclk_hz = 72000000UL;
}

/**
  * @brief  把某个 GPIO 的某个引脚配置成“通用推挽输出，2MHz”
  */
static void gpio_config_output(GPIO_TypeDef *port, uint32_t pin)
{
    volatile uint32_t *cr;
    uint32_t shift;

    cr = (pin < 8U) ? &port->CRL : &port->CRH;
    shift = (pin & 0x07UL) * 4UL;
    *cr = (*cr & ~(0xFUL << shift)) | (0x2UL << shift);   /* MODE=10(2MHz)，CNF=00(推挽) */
}

/**
  * @brief  把某个 GPIO 的某个引脚配置成“下拉输入”
  * @note   K1 电路：PA0—R7(1K)—节点，节点经 R4(4.7K) 下拉到 GND，
  *         按键 K1 把节点接到 3V3，因此空闲为低、按下为高。
  */
static void gpio_config_input_pulldown(GPIO_TypeDef *port, uint32_t pin)
{
    volatile uint32_t *cr;
    uint32_t shift;

    cr = (pin < 8U) ? &port->CRL : &port->CRH;
    shift = (pin & 0x07UL) * 4UL;
    *cr = (*cr & ~(0xFUL << shift)) | (0x8UL << shift);   /* CNF=10(上下拉)，MODE=00(输入) */
    port->ODR &= ~(1UL << pin);                           /* ODR=0 选下拉                  */
}

/**
  * @brief  毫秒级延时（用 SysTick 轮询 COUNTFLAG，不占用中断）
  */
static void delay_ms(uint32_t ms)
{
    SYSTICK->LOAD = (g_sysclk_hz / 1000UL) - 1UL;
    SYSTICK->VAL  = 0UL;
    SYSTICK->CTRL = SYSTICK_CTRL_CLKSOURCE | SYSTICK_CTRL_ENABLE;

    while (ms > 0UL) {
        while ((SYSTICK->CTRL & SYSTICK_CTRL_COUNTFLAG) == 0UL) {
        }
        ms--;
    }

    SYSTICK->CTRL = 0UL;
}

/* ============================ 指示灯 / 蜂鸣器 ============================ */

static void led_on(void)      { GPIOB->BRR  = (1UL << LED_R_PIN); }   /* 低电平点亮 */
static void led_off(void)     { GPIOB->BSRR = (1UL << LED_R_PIN); }   /* 高电平熄灭 */

#if (BEEP_ENABLE)
static void beep_on(void)     { GPIOA->BSRR = (1UL << BEEP_PIN); }    /* 高电平响   */
static void beep_off(void)    { GPIOA->BRR  = (1UL << BEEP_PIN); }    /* 低电平停   */
#else
static void beep_on(void)     { }
static void beep_off(void)    { }
#endif

/**
  * @brief  初始化 LED、蜂鸣器引脚，并先让它们处于“关”的状态
  */
static void gpio_init(void)
{
    RCC->APB2ENR |= (RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN);

    gpio_config_output(GPIOB, LED_R_PIN);
    gpio_config_output(GPIOA, BEEP_PIN);
    gpio_config_input_pulldown(GPIOA, KEY_PIN);  /* K1 = PA0，下拉输入，按下为高 */

    led_off();
    beep_off();
}

/**
  * @brief  K1 是否被按下：PA0 为高表示按下
  */
static uint8_t key_is_pressed(void)
{
    return ((GPIOA->IDR & (1UL << KEY_PIN)) != 0UL) ? 1U : 0U;
}

/**
  * @brief  “两短一长”一组：短-停-短-停-长-长停
  */
static void pattern_once(void)
{
    led_on();  beep_on();       /* 第 1 短 */
    delay_ms(SHORT_ON_MS);
    led_off(); beep_off();
    delay_ms(SHORT_OFF_MS);

    led_on();  beep_on();       /* 第 2 短 */
    delay_ms(SHORT_ON_MS);
    led_off(); beep_off();
    delay_ms(SHORT_OFF_MS);

    led_on();  beep_on();       /* 1 长 */
    delay_ms(LONG_ON_MS);
    led_off(); beep_off();
    delay_ms(GROUP_OFF_MS);
}

/* ============================ 主函数 ============================ */

/**
  * @brief  完整播放一遍：两短一长 × REPEAT_COUNT
  */
static void run_pattern(void)
{
    uint32_t i;

    for (i = 0U; i < REPEAT_COUNT; i++) {
        pattern_once();
    }
}

int main(void)
{
    clock_init();
    gpio_init();

    led_off();
    beep_off();
    delay_ms(300U);             /* 上电先静一下，方便听出第一声 */

#if (AUTO_DEMO_ON_BOOT)
    run_pattern();              /* 上电自动演示一遍（不需要可按 K1） */
#endif

    /* 之后进入按键循环：每按一次 K1，就播放一遍“两短一长 × 3” */
    for (;;) {
        if (key_is_pressed()) {
            delay_ms(KEY_DEBOUNCE_MS);      /* 消抖 */
            if (key_is_pressed()) {
                run_pattern();
                while (key_is_pressed()) {     /* 等松手，按住不会反复触发 */
                    delay_ms(10U);
                }
            }
        }
    }
}
