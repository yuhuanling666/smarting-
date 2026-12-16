/**
  ******************************************************************************
  * @file    main.c
  * @brief   野火 STM32F103 指南者：DHT11 温湿度读取 + USART1 串口输出
  * @note    硬件依据（野火_指南者原理图_2020-05-06.pdf）：
  *            - DHT11/DS18B20 接口 U16，DATA 接 PE6，板上已有 4.7K 上拉到 3V3
  *            - 串口 USART1：PA9(TX)、PA10(RX)，经 J17 接到板载 CH340 (COM3)
  *            - MCU：STM32F103VET6，HSE 8MHz × 9 = 72MHz
  *          本程序不依赖 ST 标准库/CMSIS，直接操作寄存器，Keil 里只需
  *          main.c 和启动文件即可编译（ARMCC V5）。
  *
  *          串口参数：115200 波特率，8 数据位，无校验，1 停止位。
  *          每 2 秒打印一行：
  *            [DHT11] Temp: 25.6 C, Humidity: 60.3 %RH
  *          读取失败时打印：
  *            [DHT11] read error: -1  （错误码见 dht11_read 的注释）
  ******************************************************************************
  */

#include <stdint.h>

/* ============================ 用户可调参数 ============================ */

#define DHT11_PORT        GPIOE
#define DHT11_PIN         6U      /* PE6：DHT11 DATA（U16 的 2 脚，也引出到 JP4 的 E6） */
#define DHT11_START_MS    20U     /* 主机起始信号拉低时间：数据手册 18~30ms     */
#define DHT11_SAMPLE_MS   2000U   /* 采样周期：手册要求最小 2s                 */
#define DHT11_POWERUP_MS  2000U   /* 上电后等待传感器稳定：手册要求至少 2s     */
#define UART_BAUDRATE     115200UL

/* ============================ 寄存器定义 ============================ */

#define PERIPH_BASE      0x40000000UL
#define APB2PERIPH_BASE  (PERIPH_BASE + 0x10000UL)
#define AHBPERIPH_BASE   (PERIPH_BASE + 0x20000UL)

#define GPIOA_BASE       (APB2PERIPH_BASE + 0x0800UL)
#define GPIOE_BASE       (APB2PERIPH_BASE + 0x1800UL)
#define USART1_BASE      (APB2PERIPH_BASE + 0x3800UL)
#define RCC_BASE         (AHBPERIPH_BASE + 0x1000UL)
#define FLASH_R_BASE     (AHBPERIPH_BASE + 0x2000UL)
#define SYSTICK_BASE     0xE000E010UL
#define DWT_BASE         0xE0001000UL
#define COREDEBUG_BASE   0xE000EDF0UL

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
    volatile uint32_t SR;
    volatile uint32_t DR;
    volatile uint32_t BRR;
    volatile uint32_t CR1;
    volatile uint32_t CR2;
    volatile uint32_t CR3;
    volatile uint32_t GTPR;
} USART_TypeDef;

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
    volatile uint32_t CTRL;
    volatile uint32_t CYCCNT;
} DWT_Type;

typedef struct {
    volatile uint32_t DHCSR;
    volatile uint32_t DCRSR;
    volatile uint32_t DCRDR;
    volatile uint32_t DEMCR;
} CoreDebug_Type;

#define GPIOA            ((GPIO_TypeDef *)GPIOA_BASE)
#define GPIOE            ((GPIO_TypeDef *)GPIOE_BASE)
#define USART1           ((USART_TypeDef *)USART1_BASE)
#define RCC              ((RCC_TypeDef *)RCC_BASE)
#define FLASH            ((FLASH_TypeDef *)FLASH_R_BASE)
#define SYSTICK          ((SysTick_Type *)SYSTICK_BASE)
#define DWT              ((DWT_Type *)DWT_BASE)
#define COREDEBUG        ((CoreDebug_Type *)COREDEBUG_BASE)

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
#define RCC_APB2ENR_IOPEEN   (1UL << 6)
#define RCC_APB2ENR_USART1EN (1UL << 14)

/* FLASH_ACR */
#define FLASH_ACR_PRFTBE     (1UL << 4)

/* SysTick */
#define SYSTICK_CTRL_CLKSOURCE  (1UL << 2)
#define SYSTICK_CTRL_ENABLE     (1UL << 0)
#define SYSTICK_CTRL_COUNTFLAG  (1UL << 16)

/* USART */
#define USART_SR_TXE         (1UL << 7)
#define USART_CR1_RE         (1UL << 2)
#define USART_CR1_TE         (1UL << 3)
#define USART_CR1_UE         (1UL << 13)

/* CoreDebug */
#define COREDEBUG_DEMCR_TRCENA  (1UL << 24)

/* ============================ 全局变量 ============================ */

static uint32_t g_sysclk_hz = 8000000UL;   /* 系统时钟，供延时计算使用 */
static uint32_t g_cycles_per_us = 8UL;    /* DWT 每微秒计数 */

/* ============================ 时钟 / 延时 ============================ */

/**
  * @brief  把系统时钟切到 HSE 8MHz 经 PLL ×9 得到 72MHz；
  *         如果外部晶振没起振，就保持复位后的 HSI 8MHz，程序照样能跑。
  */
static void clock_init(void)
{
    uint32_t timeout;

    RCC->CR |= RCC_CR_HSEON;
    timeout = 0x00050000UL;
    while (((RCC->CR & RCC_CR_HSERDY) == 0UL) && (timeout != 0UL)) {
        timeout--;
    }
    if ((RCC->CR & RCC_CR_HSERDY) == 0UL) {
        g_sysclk_hz = 8000000UL;
        return;
    }

    FLASH->ACR = FLASH_ACR_PRFTBE | 0x02UL;       /* 72MHz 需要 2 个等待周期 */

    RCC->CFGR &= ~(RCC_CFGR_PLLMULL | RCC_CFGR_PLLSRC);
    RCC->CFGR |= (RCC_CFGR_PLLMULL9 | RCC_CFGR_PLLSRC);
    RCC->CR |= RCC_CR_PLLON;
    while ((RCC->CR & RCC_CR_PLLRDY) == 0UL) {
    }

    /* AHB=72MHz，APB2=72MHz，APB1=36MHz */
    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);
    RCC->CFGR |= RCC_CFGR_PPRE1_DIV2;

    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) {
    }

    g_sysclk_hz = 72000000UL;
}

/**
  * @brief  打开 DWT 周期计数器，用它做微秒级延时和脉冲宽度测量。
  * @note   72MHz 时 CYCCNT 每微秒增加 72，计数精度远高于 DHT11 要求的
  *         微秒级脉宽判断。
  */
static void dwt_init(void)
{
    COREDEBUG->DEMCR |= COREDEBUG_DEMCR_TRCENA;
    DWT->CYCCNT = 0UL;
    DWT->CTRL |= 1UL;                              /* CYCCNTENA */
    g_cycles_per_us = g_sysclk_hz / 1000000UL;
}

/**
  * @brief  毫秒级延时（SysTick 轮询 COUNTFLAG，不占用中断）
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

/**
  * @brief  微秒级延时（DWT 周期计数）
  */
static void delay_us(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t wait = us * g_cycles_per_us;

    while ((DWT->CYCCNT - start) < wait) {
    }
}

/* ============================ GPIO ============================ */

/**
  * @brief  把某个 GPIO 的某个引脚配置成复用推挽输出（50MHz），用于 USART TX
  */
static void gpio_config_af_pushpull(GPIO_TypeDef *port, uint32_t pin)
{
    volatile uint32_t *cr;
    uint32_t shift;

    cr = (pin < 8U) ? &port->CRL : &port->CRH;
    shift = (pin & 0x07UL) * 4UL;
    *cr = (*cr & ~(0xFUL << shift)) | (0xBUL << shift);   /* CNF=10, MODE=11 */
}

/**
  * @brief  把某个 GPIO 的某个引脚配置成浮空输入
  */
static void gpio_config_input_floating(GPIO_TypeDef *port, uint32_t pin)
{
    volatile uint32_t *cr;
    uint32_t shift;

    cr = (pin < 8U) ? &port->CRL : &port->CRH;
    shift = (pin & 0x07UL) * 4UL;
    *cr = (*cr & ~(0xFUL << shift)) | (0x4UL << shift);   /* CNF=01, MODE=00 */
}

/* ============================ USART1 ============================ */

/**
  * @brief  初始化 USART1：PA9=TX(复用推挽)，PA10=RX(浮空输入)，115200 8N1
  * @note   USART1 在 APB2 上，本程序 APB2 = HCLK = 72MHz。
  */
static void uart_init(void)
{
    RCC->APB2ENR |= (RCC_APB2ENR_IOPAEN | RCC_APB2ENR_USART1EN);

    gpio_config_af_pushpull(GPIOA, 9U);         /* PA9  = USART1_TX */
    gpio_config_input_floating(GPIOA, 10U);     /* PA10 = USART1_RX */

    USART1->CR1 = 0UL;
    USART1->CR2 = 0UL;
    USART1->CR3 = 0UL;

    /* BRR = fPCLK / baud（16 倍过采样时等价于 USARTDIV×16） */
    USART1->BRR = (g_sysclk_hz + (UART_BAUDRATE / 2UL)) / UART_BAUDRATE;

    USART1->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;
}

static void uart_putc(char c)
{
    while ((USART1->SR & USART_SR_TXE) == 0UL) {
    }
    USART1->DR = (uint8_t)c;
}

static void uart_puts(const char *s)
{
    while (*s != '\0') {
        uart_putc(*s++);
    }
}

static void uart_put_u32(uint32_t value)
{
    char buf[11];
    uint32_t i = 0UL;

    if (value == 0UL) {
        uart_putc('0');
        return;
    }
    while ((value > 0UL) && (i < sizeof(buf))) {
        buf[i++] = (char)('0' + (value % 10UL));
        value /= 10UL;
    }
    while (i > 0UL) {
        uart_putc(buf[--i]);
    }
}

static void uart_put_i32(int32_t value)
{
    if (value < 0) {
        uart_putc('-');
        value = -value;
    }
    uart_put_u32((uint32_t)value);
}

/* ============================ DHT11 ============================ */

/**
  * @brief  DHT11 数据引脚切换为开漏输出，用于主机拉低起始信号
  * @note   PE6 外部已有 4.7K 上拉，释放总线时切回输入(并打开内部上拉)。
  *         开漏输出：CNF=01，MODE=10（2MHz）。
  */
static void dht11_pin_output(void)
{
    volatile uint32_t *cr = &DHT11_PORT->CRL;
    uint32_t shift = (DHT11_PIN & 0x07UL) * 4UL;

    *cr = (*cr & ~(0xFUL << shift)) | (0x6UL << shift);
}

/**
  * @brief  DHT11 数据引脚释放总线并切换为输入
  * @note   板上已有 R25(4.7K) 上拉；这里再把 STM32 内部上拉也打开，
  *         即使外部上拉未焊/接触不良，单总线也能可靠回到高电平。
  *         输入上下拉由 ODR 选择：ODR=1 为上拉。所以先置 ODR=1 释放总线，
  *         再切到 CNF=10(上下拉)、MODE=00(输入)。
  */
static void dht11_pin_input(void)
{
    volatile uint32_t *cr = &DHT11_PORT->CRL;
    uint32_t shift = (DHT11_PIN & 0x07UL) * 4UL;

    DHT11_PORT->BSRR = (1UL << DHT11_PIN);            /* ODR=1：释放总线/选上拉 */
    *cr = (*cr & ~(0xFUL << shift)) | (0x8UL << shift); /* CNF=10, MODE=00 */
}

static uint8_t dht11_line_level(void)
{
    return (uint8_t)((DHT11_PORT->IDR >> DHT11_PIN) & 1UL);
}

/**
  * @brief  等待数据线变成指定电平，超时返回 -1
  * @param  level       0/1
  * @param  timeout_us  超时时间（微秒）
  */
static int dht11_wait_level(uint8_t level, uint32_t timeout_us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t timeout_cycles = timeout_us * g_cycles_per_us;

    while (dht11_line_level() != level) {
        if ((DWT->CYCCNT - start) > timeout_cycles) {
            return -1;
        }
    }
    return 0;
}

/**
  * @brief  读取一次 DHT11（40 位：湿度整数、湿度小数、温度整数、温度小数、校验）
  * @param  out  至少 5 字节，成功时写入 5 个原始字节
  * @retval 0   成功
  * @retval -1  等传感器起始响应低电平超时（传感器没插好/没上拉/未供电）
  * @retval -2  响应低电平没有结束
  * @retval -3  响应高电平没有结束
  * @retval -4  等待某一位的低电平结束超时
  * @retval -5  测量某一位高电平宽度超时
  * @retval -6  校验和错误
  */
static int dht11_read(uint8_t *out)
{
    uint8_t data[5] = {0U, 0U, 0U, 0U, 0U};
    uint32_t start;
    uint32_t high_cycles;
    uint32_t i;

    /* 1. 主机发送起始信号：拉低 20ms（手册要求 18~30ms） */
    dht11_pin_output();
    DHT11_PORT->BRR = (1UL << DHT11_PIN);       /* 开漏输出 0 = 拉低总线 */
    delay_ms(DHT11_START_MS);

    /* 2. 释放总线，切换为输入，等待传感器响应 */
    dht11_pin_input();

    /* 响应过程：低 83us → 高 87us，然后进入数据位传输。
     * 超时给得比手册值宽裕一些，兼容上拉偏弱/模块响应偏慢的情况。 */
    if (dht11_wait_level(0U, 1000UL) != 0) {
        return -1;                              /* 没等到传感器拉低 */
    }
    if (dht11_wait_level(1U, 1000UL) != 0) {
        return -2;                              /* 响应低电平未结束 */
    }
    if (dht11_wait_level(0U, 1000UL) != 0) {
        return -3;                              /* 响应高电平未结束 */
    }

    /* 3. 连续读取 40 位，先读高位 */
    for (i = 0UL; i < 40UL; i++) {
        /* 每一位先有约 50us 低电平，等它结束（上升沿） */
        if (dht11_wait_level(1U, 500UL) != 0) {
            return -4;
        }

        /* 高电平持续时间：约 26us 表示 0，约 70us 表示 1 */
        start = DWT->CYCCNT;
        if (dht11_wait_level(0U, 500UL) != 0) {
            return -5;
        }
        high_cycles = DWT->CYCCNT - start;

        data[i >> 3] = (uint8_t)(data[i >> 3] << 1);
        if (high_cycles > (45UL * g_cycles_per_us)) {
            data[i >> 3] |= 0x01U;
        }
    }

    /* 4. 校验：前 4 字节之和的低 8 位应等于第 5 字节 */
    if ((uint8_t)(data[0] + data[1] + data[2] + data[3]) != data[4]) {
        return -6;
    }

    out[0] = data[0];
    out[1] = data[1];
    out[2] = data[2];
    out[3] = data[3];
    out[4] = data[4];
    return 0;
}

/* ============================ 串口输出 ============================ */

/**
  * @brief  按固定格式打印一行温湿度
  * @note   湿度/温度的“小数”字节按 0.1 处理（DHT11 实际常见读数为整数，
  *         小数位通常为 0）。温度小数字节的 bit7 为符号位。
  */
static void print_reading(const uint8_t d[5])
{
    uint32_t h10 = (uint32_t)d[0] * 10UL + (uint32_t)d[1];
    uint32_t t_mag10 = (uint32_t)d[2] * 10UL + (uint32_t)(d[3] & 0x7FU);
    uint8_t t_negative = ((d[3] & 0x80U) != 0U) ? 1U : 0U;

    uart_puts("[DHT11] Temp: ");
    if (t_negative != 0U) {
        uart_putc('-');
    }
    uart_put_u32(t_mag10 / 10UL);
    uart_putc('.');
    uart_put_u32(t_mag10 % 10UL);
    uart_puts(" C, Humidity: ");
    uart_put_u32(h10 / 10UL);
    uart_putc('.');
    uart_put_u32(h10 % 10UL);
    uart_puts(" %RH\r\n");
}

/* ============================ 主函数 ============================ */

int main(void)
{
    uint8_t dht_data[5];
    int ret;

    clock_init();
    dwt_init();
    uart_init();

    /* 打开 GPIOE 时钟后，把 PE6 设为输入（总线由上拉保持高电平） */
    RCC->APB2ENR |= RCC_APB2ENR_IOPEEN;
    dht11_pin_input();

    uart_puts("\r\n[DHT11] USART1 115200 8N1 ready, waiting for sensor...\r\n");

    /* 上电后至少等待 2s，让 DHT11 完成初始化 */
    delay_ms(DHT11_POWERUP_MS);

    for (;;) {
        ret = dht11_read(dht_data);
        if (ret == 0) {
            print_reading(dht_data);
        } else {
            uart_puts("[DHT11] read error: ");
            uart_put_i32((int32_t)ret);
            uart_puts("\r\n");
        }

        /* 采样周期要求不小于 2s；串口打印本身再占用几毫秒 */
        delay_ms(DHT11_SAMPLE_MS);
        delay_us(200UL);            /* 稍微多等一点，确保 > 2s */
    }
}
