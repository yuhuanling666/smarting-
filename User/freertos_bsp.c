/*
 * STM32F103 最小板级支持（FreeRTOS 版本共用）
 *
 * 原裸机程序中的 clock_init()、GPIO 配置、USART1 收发和 DWT 微秒计数
 * 集中到这里，新版本的多个 Demo 共用，避免重复定义寄存器。
 *
 * 与旧版本的关键区别：
 *   - 不再配置或轮询 SysTick。SysTick 由 FreeRTOS 移植层（port.c）负责。
 *   - FreeRTOSConfig.h 中的 configCPU_CLOCK_HZ 引用运行期变量 g_sysclk_hz，
 *     因此原工程“HSE 起振失败退回 HSI 8MHz”的行为仍可保留。
 */

#include "FreeRTOS.h"
#include "task.h"
#include "freertos_bsp.h"

uint32_t g_sysclk_hz = 8000000UL;
uint32_t g_cycles_per_us = 8UL;

/* 启动文件需要，真正时钟配置在 bsp_clock_init() 中完成。 */
void SystemInit( void )
{
}

/*
 * 配置系统时钟：HSE 8MHz 经 PLL 9 倍频到 72MHz。
 * 如果外部晶振没有起振，保持复位后的 HSI 8MHz；FreeRTOS 的 tick 频率
 * 也会由运行期 g_sysclk_hz 重新计算，因此不会把 tick 配错。
 */
void bsp_clock_init( void )
{
    uint32_t timeout;

    /*
     * 显式把向量表指向 Flash 起始地址。
     * 如果程序不是经过硬件复位、而是由 BootLoader 的 Go 命令直接跳到
     * 0x08000000，VTOR 可能还保留在 BootLoader 的值上；FreeRTOS 使用
     * SVC/PendSV/SysTick 中断，必须保证异常向量从应用自己的向量表取。
     * 参考 STM32F10xxx Cortex-M3 programming manual 4.4.3 节。
     */
    SCB_VTOR = 0x08000000UL;

    RCC->CR |= RCC_CR_HSEON;
    timeout = 0x00050000UL;
    while( ( ( RCC->CR & RCC_CR_HSERDY ) == 0UL ) && ( timeout != 0UL ) )
    {
        timeout--;
    }

    if( ( RCC->CR & RCC_CR_HSERDY ) == 0UL )
    {
        g_sysclk_hz = 8000000UL;
        return;
    }

    /* 72MHz 需要 2 个 Flash 等待周期，并打开预取。 */
    FLASH->ACR = FLASH_ACR_PRFTBE | FLASH_ACR_LATENCY_2;

    /* PLL 时钟源选 HSE，9 倍频：8MHz x 9 = 72MHz。 */
    RCC->CFGR &= ~( RCC_CFGR_PLLSRC | RCC_CFGR_PLLMULL );
    RCC->CFGR |= ( RCC_CFGR_PLLSRC | RCC_CFGR_PLLMULL9 );

    RCC->CR |= RCC_CR_PLLON;
    while( ( RCC->CR & RCC_CR_PLLRDY ) == 0UL )
    {
    }

    /* AHB=72MHz，APB2=72MHz，APB1=36MHz。 */
    RCC->CFGR &= ~( RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2 );
    RCC->CFGR |= RCC_CFGR_PPRE1_DIV2;

    /* 系统时钟切换到 PLL，并等待切换完成。 */
    RCC->CFGR = ( RCC->CFGR & ~RCC_CFGR_SW ) | RCC_CFGR_SW_PLL;
    while( ( RCC->CFGR & RCC_CFGR_SWS ) != RCC_CFGR_SWS_PLL )
    {
    }

    g_sysclk_hz = 72000000UL;
}

/* 打开 DWT 周期计数器，用于 DHT11 的微秒级脉宽测量与延时。 */
void bsp_dwt_init( void )
{
    COREDEBUG->DEMCR |= COREDEBUG_DEMCR_TRCENA;
    DWT->CYCCNT = 0UL;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA;
    g_cycles_per_us = g_sysclk_hz / 1000000UL;
}

uint32_t bsp_dwt_cycles( void )
{
    return DWT->CYCCNT;
}

void bsp_delay_us( uint32_t us )
{
    uint32_t start = DWT->CYCCNT;
    uint32_t wait = us * g_cycles_per_us;

    while( ( DWT->CYCCNT - start ) < wait )
    {
    }
}

/* ============================== GPIO ============================== */

void bsp_gpio_config_output( GPIO_TypeDef * port, uint32_t pin )
{
    volatile uint32_t * cr;
    uint32_t shift;

    cr = ( pin < 8UL ) ? &port->CRL : &port->CRH;
    shift = ( pin & 0x07UL ) * 4UL;

    /* MODE=10（输出 2MHz），CNF=00（通用推挽）。 */
    *cr = ( *cr & ~( 0xFUL << shift ) ) | ( 0x2UL << shift );
}

void bsp_gpio_config_input_pulldown( GPIO_TypeDef * port, uint32_t pin )
{
    volatile uint32_t * cr;
    uint32_t shift;

    cr = ( pin < 8UL ) ? &port->CRL : &port->CRH;
    shift = ( pin & 0x07UL ) * 4UL;

    /* MODE=00（输入），CNF=10（上下拉）；ODR=0 选择下拉。 */
    *cr = ( *cr & ~( 0xFUL << shift ) ) | ( 0x8UL << shift );
    port->ODR &= ~( 1UL << pin );
}

void bsp_gpio_config_input_floating( GPIO_TypeDef * port, uint32_t pin )
{
    volatile uint32_t * cr;
    uint32_t shift;

    cr = ( pin < 8UL ) ? &port->CRL : &port->CRH;
    shift = ( pin & 0x07UL ) * 4UL;

    /* MODE=00（输入），CNF=01（浮空）。 */
    *cr = ( *cr & ~( 0xFUL << shift ) ) | ( 0x4UL << shift );
}

void bsp_gpio_config_af_pushpull( GPIO_TypeDef * port, uint32_t pin )
{
    volatile uint32_t * cr;
    uint32_t shift;

    cr = ( pin < 8UL ) ? &port->CRL : &port->CRH;
    shift = ( pin & 0x07UL ) * 4UL;

    /* MODE=11（输出 50MHz），CNF=10（复用推挽）。 */
    *cr = ( *cr & ~( 0xFUL << shift ) ) | ( 0xBUL << shift );
}

/* ============================== USART1 ============================= */

void bsp_usart1_init( uint32_t baud )
{
    RCC->APB2ENR |= ( RCC_APB2ENR_IOPAEN | RCC_APB2ENR_USART1EN );

    /* PA9 = USART1_TX（复用推挽 50MHz），PA10 = USART1_RX（浮空输入）。 */
    bsp_gpio_config_af_pushpull( GPIOA, 9U );
    bsp_gpio_config_input_floating( GPIOA, 10U );

    USART1->CR1 = 0UL;
    USART1->CR2 = 0UL;
    USART1->CR3 = 0UL;

    /* 16 倍过采样下，BRR = fPCLK / baud；本工程 APB2 = HCLK。 */
    USART1->BRR = ( g_sysclk_hz + ( baud / 2UL ) ) / baud;

    USART1->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;
}

void bsp_usart1_send_byte( uint8_t data )
{
    while( ( USART1->SR & USART_SR_TXE ) == 0UL )
    {
    }
    USART1->DR = data;
}

void bsp_usart1_send_string( const char * text )
{
    while( *text != '\0' )
    {
        bsp_usart1_send_byte( ( uint8_t ) *text );
        text++;
    }
}

void bsp_usart1_send_u32( uint32_t value )
{
    char buf[ 11 ];
    uint32_t i = 0UL;

    if( value == 0UL )
    {
        bsp_usart1_send_byte( ( uint8_t ) '0' );
        return;
    }

    while( ( value > 0UL ) && ( i < sizeof( buf ) ) )
    {
        buf[ i++ ] = ( char ) ( '0' + ( value % 10UL ) );
        value /= 10UL;
    }

    while( i > 0UL )
    {
        bsp_usart1_send_byte( ( uint8_t ) buf[ --i ] );
    }
}

void bsp_usart1_send_i32( int32_t value )
{
    if( value < 0 )
    {
        bsp_usart1_send_byte( ( uint8_t ) '-' );
        value = -value;
    }
    bsp_usart1_send_u32( ( uint32_t ) value );
}

/* 打开 USART1 的 RXNE 与 IDLE 中断（NVIC 使能由应用层完成）。 */
void bsp_usart1_enable_rx_interrupts( void )
{
    USART1->CR1 |= ( USART_CR1_RXNEIE | USART_CR1_IDLEIE );
}

/* ============================== NVIC ============================== */

/*
 * STM32F103 实现 4 位中断优先级。PRIGROUP=0 表示 4 位全部用于抢占优先级，
 * 与 FreeRTOS 的 Cortex-M3 移植要求一致。
 * 参考 STM32F10xxx Cortex-M3 programming manual 2.3.6 节（第 38 页）。
 */
void bsp_nvic_priority_group_4( void )
{
    SCB_AIRCR = ( 0x05FAUL << 16 ) | ( 0UL << 8 );
}

/* V9 移植层要求 configMAX_SYSCALL_INTERRUPT_PRIORITY 的值按高 4 位摆放。 */
void bsp_nvic_set_priority( uint32_t irq, uint8_t priority )
{
    NVIC_IPR[ irq ] = ( uint8_t ) ( priority << 4U );
}

void bsp_nvic_enable_irq( uint32_t irq )
{
    NVIC_ISER[ irq >> 5U ] |= ( 1UL << ( irq & 31U ) );
}

/* ============================== FreeRTOS 钩子 ===================== */

void vApplicationStackOverflowHook( TaskHandle_t xTask, char * pcTaskName )
{
    ( void ) xTask;
    ( void ) pcTaskName;

    taskDISABLE_INTERRUPTS();
    for( ;; )
    {
    }
}

void vApplicationMallocFailedHook( void )
{
    taskDISABLE_INTERRUPTS();
    for( ;; )
    {
    }
}

void vApplicationAssertFailed( const char * pcFile, uint32_t ulLine )
{
    ( void ) pcFile;
    ( void ) ulLine;

    taskDISABLE_INTERRUPTS();
    for( ;; )
    {
    }
}
