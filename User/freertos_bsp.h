/*
 * STM32F103 最小板级支持（FreeRTOS 版本共用）
 *
 * 寄存器定义沿用原工程（RCC / FLASH / GPIO / USART1 / DWT），便于与旧版对照。
 * 与本次参考资料直接相关的部分是内核外设：
 *   - NVIC 的 ISER、IPR（STM32F10xxx Cortex-M3 programming manual 4.3 节）
 *   - 优先级分组 AIRCR.PRIGROUP（同一手册 2.3.6 节）
 *   - SysTick 不再由本文件配置，它由 FreeRTOS 的 Cortex-M3 移植接管
 *
 * DWT->CYCCNT 仅用于 DHT11 需要的微秒级脉宽测量。参考手册明确说明其不包含
 * 调试组件，这里保留原工程已有的写法，不与 FreeRTOS 的 SysTick 冲突。
 */

#ifndef FREERTOS_BSP_H
#define FREERTOS_BSP_H

#include <stdint.h>

/* ============================== 基地址 ============================== */

#define PERIPH_BASE          0x40000000UL
#define APB2PERIPH_BASE      ( PERIPH_BASE + 0x10000UL )
#define AHBPERIPH_BASE       ( PERIPH_BASE + 0x20000UL )

#define GPIOA_BASE           ( APB2PERIPH_BASE + 0x0800UL )
#define GPIOB_BASE           ( APB2PERIPH_BASE + 0x0C00UL )
#define GPIOC_BASE           ( APB2PERIPH_BASE + 0x1000UL )
#define GPIOE_BASE           ( APB2PERIPH_BASE + 0x1800UL )
#define USART1_BASE          ( APB2PERIPH_BASE + 0x3800UL )
#define RCC_BASE             ( AHBPERIPH_BASE + 0x1000UL )
#define FLASH_R_BASE         ( AHBPERIPH_BASE + 0x2000UL )

#define DWT_BASE             0xE0001000UL
#define COREDEBUG_BASE       0xE000EDF0UL
#define SCB_AIRCR            ( *( volatile uint32_t * ) 0xE000ED0CUL )
#define SCB_VTOR             ( *( volatile uint32_t * ) 0xE000ED08UL )
#define NVIC_ISER            ( ( volatile uint32_t * ) 0xE000E100UL )
#define NVIC_IPR             ( ( volatile uint8_t * ) 0xE000E400UL )

/* ============================== 寄存器 ============================== */

typedef struct
{
    volatile uint32_t CRL;
    volatile uint32_t CRH;
    volatile uint32_t IDR;
    volatile uint32_t ODR;
    volatile uint32_t BSRR;
    volatile uint32_t BRR;
    volatile uint32_t LCKR;
} GPIO_TypeDef;

typedef struct
{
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

typedef struct
{
    volatile uint32_t ACR;
} FLASH_TypeDef;

typedef struct
{
    volatile uint32_t SR;
    volatile uint32_t DR;
    volatile uint32_t BRR;
    volatile uint32_t CR1;
    volatile uint32_t CR2;
    volatile uint32_t CR3;
    volatile uint32_t GTPR;
} USART_TypeDef;

typedef struct
{
    volatile uint32_t CTRL;
    volatile uint32_t CYCCNT;
} DWT_Type;

typedef struct
{
    volatile uint32_t DHCSR;
    volatile uint32_t DCRSR;
    volatile uint32_t DCRDR;
    volatile uint32_t DEMCR;
} CoreDebug_Type;

#define GPIOA                ( ( GPIO_TypeDef * ) GPIOA_BASE )
#define GPIOB                ( ( GPIO_TypeDef * ) GPIOB_BASE )
#define GPIOC                ( ( GPIO_TypeDef * ) GPIOC_BASE )
#define GPIOE                ( ( GPIO_TypeDef * ) GPIOE_BASE )
#define USART1               ( ( USART_TypeDef * ) USART1_BASE )
#define RCC                  ( ( RCC_TypeDef * ) RCC_BASE )
#define FLASH                ( ( FLASH_TypeDef * ) FLASH_R_BASE )
#define DWT                  ( ( DWT_Type * ) DWT_BASE )
#define COREDEBUG            ( ( CoreDebug_Type * ) COREDEBUG_BASE )

/* RCC_CR */
#define RCC_CR_HSEON         ( 1UL << 16 )
#define RCC_CR_HSERDY        ( 1UL << 17 )
#define RCC_CR_PLLON         ( 1UL << 24 )
#define RCC_CR_PLLRDY        ( 1UL << 25 )

/* RCC_CFGR */
#define RCC_CFGR_SW              ( 3UL << 0 )
#define RCC_CFGR_SW_PLL          ( 2UL << 0 )
#define RCC_CFGR_SWS             ( 3UL << 2 )
#define RCC_CFGR_SWS_PLL         ( 2UL << 2 )
#define RCC_CFGR_HPRE            ( 0xFUL << 4 )
#define RCC_CFGR_PPRE1           ( 7UL << 8 )
#define RCC_CFGR_PPRE1_DIV2      ( 4UL << 8 )
#define RCC_CFGR_PPRE2           ( 7UL << 11 )
#define RCC_CFGR_PLLSRC          ( 1UL << 16 )
#define RCC_CFGR_PLLMULL         ( 0xFUL << 18 )
#define RCC_CFGR_PLLMULL9        ( 7UL << 18 )

/* RCC_APB2ENR */
#define RCC_APB2ENR_IOPAEN       ( 1UL << 2 )
#define RCC_APB2ENR_IOPBEN       ( 1UL << 3 )
#define RCC_APB2ENR_IOPCEN       ( 1UL << 4 )
#define RCC_APB2ENR_IOPEEN       ( 1UL << 6 )
#define RCC_APB2ENR_USART1EN     ( 1UL << 14 )

/* FLASH_ACR */
#define FLASH_ACR_PRFTBE         ( 1UL << 4 )
#define FLASH_ACR_LATENCY_2      ( 2UL << 0 )

/* USART */
#define USART_SR_PE              ( 1UL << 0 )
#define USART_SR_FE              ( 1UL << 1 )
#define USART_SR_NE              ( 1UL << 2 )
#define USART_SR_ORE             ( 1UL << 3 )
#define USART_SR_IDLE            ( 1UL << 4 )
#define USART_SR_RXNE            ( 1UL << 5 )
#define USART_SR_TXE             ( 1UL << 7 )
#define USART_SR_ERRORS          ( USART_SR_PE | USART_SR_FE | USART_SR_NE | USART_SR_ORE )
#define USART_CR1_RE             ( 1UL << 2 )
#define USART_CR1_TE             ( 1UL << 3 )
#define USART_CR1_IDLEIE         ( 1UL << 4 )
#define USART_CR1_RXNEIE         ( 1UL << 5 )
#define USART_CR1_UE             ( 1UL << 13 )

/* DWT / CoreDebug */
#define COREDEBUG_DEMCR_TRCENA   ( 1UL << 24 )
#define DWT_CTRL_CYCCNTENA       ( 1UL << 0 )

/* NVIC */
#define BSP_USART1_IRQn          37U

/* ============================== 全局变量 ============================ */

extern uint32_t g_sysclk_hz;
extern uint32_t g_cycles_per_us;

/* ============================== 函数声明 ============================ */

void SystemInit( void );

void bsp_clock_init( void );
void bsp_dwt_init( void );
uint32_t bsp_dwt_cycles( void );
void bsp_delay_us( uint32_t us );

void bsp_gpio_config_output( GPIO_TypeDef * port, uint32_t pin );
void bsp_gpio_config_input_pulldown( GPIO_TypeDef * port, uint32_t pin );
void bsp_gpio_config_input_floating( GPIO_TypeDef * port, uint32_t pin );
void bsp_gpio_config_af_pushpull( GPIO_TypeDef * port, uint32_t pin );

void bsp_usart1_init( uint32_t baud );
void bsp_usart1_send_byte( uint8_t data );
void bsp_usart1_send_string( const char * text );
void bsp_usart1_send_u32( uint32_t value );
void bsp_usart1_send_i32( int32_t value );
void bsp_usart1_enable_rx_interrupts( void );

void bsp_nvic_priority_group_4( void );
void bsp_nvic_set_priority( uint32_t irq, uint8_t priority );
void bsp_nvic_enable_irq( uint32_t irq );

#endif /* FREERTOS_BSP_H */
