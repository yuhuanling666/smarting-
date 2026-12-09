/**
  ******************************************************************************
  * @file    main.c
  * @brief   野火 STM32F103 指南者：RGB 三原色依次点亮，再做两两混色，最后白色
  *
  * 硬件依据（野火_指南者原理图_2020-05-06.pdf，第 2 页 "LED" 部分）：
  *   - RGB 灯为共阳极，阳极接 3V3；阴极分别经限流电阻接 MCU
  *   - LED_R = PB5，R26 = 470R，低电平点亮
  *   - LED_G = PB0，R24 = 330R，低电平点亮
  *   - LED_B = PB1，R44 = 100R，低电平点亮
  *   - MCU：STM32F103VET6，8MHz 晶振，LQFP100
  *
  * 演示顺序（颜色之间无熄灭间隔，白色保持 1.5s 后直接回到红色）：
  *   红 -> 绿 -> 蓝 -> 黄(红+绿) -> 青(绿+蓝) -> 紫(蓝+红) -> 白(三色全亮) -> 循环
  *
  * 说明：
  *   1. 本程序直接操作寄存器，不依赖 ST 标准外设库/CMSIS，工程里只需要
  *      main.c 和 startup_stm32f103.s。
  *   2. 启动文件会调用 SystemInit()，本文件提供一个空实现；真正的 72MHz
  *      时钟配置在 main() 里由 clock_init() 完成。
  ******************************************************************************
  */

#include <stdint.h>

/* ============================== 可调参数 ============================== */

#define SINGLE_ON_MS      1000U   /* 单色（红/绿/蓝）点亮时间，单位 ms       */
#define MIX_ON_MS         1200U   /* 两两混色点亮时间，单位 ms               */
#define WHITE_ON_MS       1500U   /* 一轮最后的白色（三色全亮）时间，单位 ms */

/* ============================== 引脚定义 ============================== */

#define LED_R_PIN          5U     /* PB5，红色，低电平点亮                   */
#define LED_G_PIN          0U     /* PB0，绿色，低电平点亮                   */
#define LED_B_PIN          1U     /* PB1，蓝色，低电平点亮                   */

#define LED_R              (1UL << LED_R_PIN)
#define LED_G              (1UL << LED_G_PIN)
#define LED_B              (1UL << LED_B_PIN)
#define LED_ALL            (LED_R | LED_G | LED_B)

/* ============================ 寄存器定义 ============================== */

#define PERIPH_BASE        0x40000000UL
#define APB2PERIPH_BASE    (PERIPH_BASE + 0x10000UL)
#define AHBPERIPH_BASE     (PERIPH_BASE + 0x20000UL)

#define GPIOB_BASE         (APB2PERIPH_BASE + 0x0C00UL)
#define RCC_BASE           (AHBPERIPH_BASE + 0x1000UL)
#define FLASH_R_BASE       (AHBPERIPH_BASE + 0x2000UL)
#define SYSTICK_BASE       0xE000E010UL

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

#define GPIOB              ((GPIO_TypeDef *)GPIOB_BASE)
#define RCC                ((RCC_TypeDef *)RCC_BASE)
#define FLASH              ((FLASH_TypeDef *)FLASH_R_BASE)
#define SYSTICK            ((SysTick_Type *)SYSTICK_BASE)

/* RCC_CR */
#define RCC_CR_HSEON       (1UL << 16)
#define RCC_CR_HSERDY      (1UL << 17)
#define RCC_CR_PLLON       (1UL << 24)
#define RCC_CR_PLLRDY      (1UL << 25)

/* RCC_CFGR */
#define RCC_CFGR_SW            (3UL << 0)
#define RCC_CFGR_SW_PLL        (2UL << 0)
#define RCC_CFGR_SWS           (3UL << 2)
#define RCC_CFGR_SWS_PLL       (2UL << 2)
#define RCC_CFGR_PPRE1         (7UL << 8)
#define RCC_CFGR_PPRE1_DIV2    (4UL << 8)
#define RCC_CFGR_PLLSRC        (1UL << 16)
#define RCC_CFGR_PLLMULL       (0xFUL << 18)
#define RCC_CFGR_PLLMULL9      (7UL << 18)

/* RCC_APB2ENR */
#define RCC_APB2ENR_IOPBEN     (1UL << 3)

/* FLASH_ACR */
#define FLASH_ACR_PRFTBE       (1UL << 4)
#define FLASH_ACR_LATENCY_2    (2UL << 0)

/* SysTick */
#define SYSTICK_CTRL_CLKSOURCE (1UL << 2)
#define SYSTICK_CTRL_ENABLE    (1UL << 0)
#define SYSTICK_CTRL_COUNTFLAG (1UL << 16)

/* ============================== 全局变量 ============================== */

static uint32_t g_sysclk_hz = 8000000UL;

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
  * @brief  把一个 GPIOB 引脚配置为通用推挽输出（2MHz）
  * @param  pin 引脚号 0~15
  */
static void gpio_config_output(uint32_t pin)
{
    volatile uint32_t *cr;
    uint32_t shift;

    cr = (pin < 8UL) ? &GPIOB->CRL : &GPIOB->CRH;
    shift = (pin & 0x07UL) * 4UL;

    /* MODE=10（输出 2MHz），CNF=00（通用推挽） */
    *cr = (*cr & ~(0xFUL << shift)) | (0x2UL << shift);
}

/**
  * @brief  毫秒级延时，使用 SysTick 轮询 COUNTFLAG，不占用中断
  * @param  ms 延时毫秒数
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

/* ============================== LED 控制 ============================== */

/**
  * @brief  初始化 PB0/PB1/PB5 为推挽输出，并让三个灯全灭
  */
static void led_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;

    /* 先把输出数据寄存器置 1，配置成输出的瞬间不会误亮 */
    GPIOB->BSRR = LED_ALL;

    gpio_config_output(LED_R_PIN);
    gpio_config_output(LED_G_PIN);
    gpio_config_output(LED_B_PIN);

    /* 共阳极：输出高电平 = 灭 */
    GPIOB->BSRR = LED_ALL;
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
  * @brief  显示一种颜色并保持一段时间，随后直接切换下一种颜色
  * @param  color_mask 颜色对应的灯位掩码
  * @param  on_ms      点亮持续时间
  * @note   颜色之间不插入全灭间隔，下一次 led_set() 会直接覆盖当前状态
  */
static void show_color(uint32_t color_mask, uint32_t on_ms)
{
    led_set(color_mask);
    delay_ms(on_ms);
}

/* ================================ 主函数 ============================== */

int main(void)
{
    clock_init();
    led_init();

    for (;;) {
        /* 三原色依次单独点亮 */
        show_color(LED_R, SINGLE_ON_MS);              /* 红           */
        show_color(LED_G, SINGLE_ON_MS);              /* 绿           */
        show_color(LED_B, SINGLE_ON_MS);              /* 蓝           */

        /* 两两融合 */
        show_color(LED_R | LED_G, MIX_ON_MS);         /* 红 + 绿 = 黄 */
        show_color(LED_G | LED_B, MIX_ON_MS);         /* 绿 + 蓝 = 青 */
        show_color(LED_B | LED_R, MIX_ON_MS);         /* 蓝 + 红 = 紫 */

        /* 一轮结束：三色全亮显示白色，之后直接回到红色重新开始 */
        show_color(LED_ALL, WHITE_ON_MS);             /* 白           */
    }
}
