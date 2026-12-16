/**
  ******************************************************************************
  * @file    main_dht11_freertos.c
  * @brief   野火 STM32F103 指南者：DHT11 温湿度读取 + USART1 串口输出
  *          FreeRTOS 版本（保留原 main.c 不变）
  *
  * 与旧版 main.c 的对应关系：
  *   - 旧版 delay_ms() 用 SysTick 轮询，FreeRTOS 使用 vTaskDelay()/软件定时器；
  *     新版本不再直接配置 SysTick，SysTick 由 FreeRTOS 的 Cortex-M3 移植使用。
  *   - 旧版主循环每 2s 读取一次；新版本用 FreeRTOS 软件定时器产生 2s 周期，
  *     通过任务通知唤醒 DHT11 任务。
  *   - 旧版直接调用串口打印；新版本由 DHT11 任务把结果放入队列，
  *     串口任务从队列取出并格式化输出（队列是 FreeRTOS 的任务间通信对象）。
  *   - DHT11 的微秒级脉宽测量仍使用 DWT->CYCCNT（与旧版相同），因为
  *     FreeRTOS tick 为 1ms，不能用于测量 26us/70us 的数据位。
  *
  * 参考资料：
  *   - FreeRTOS_Reference_Manual_V9.0.0.pdf
  *       2.6 xTaskCreate()（p.32）、2.9 vTaskDelay()（p.46）、
  *       3.3 xQueueCreate()（p.160）、3.22 xQueueSend()（p.197）、
  *       3.16 xQueueReceive()（p.184）、5.3 xTimerCreate()（p.257）、
  *       5.11 xTimerStart()（p.288）、2.18 xTaskNotifyGive()（p.113）、
  *       2.21 ulTaskNotifyTake()（p.121）
  *   - Mastering_the_FreeRTOS_Real_Time_Kernel：第 2 章 Heap、第 5 章软件定时器、
  *     第 4 章队列、第 9 章任务通知
  *   - GPIO/USART1 的寄存器驱动沿用原工程；DWT 微秒计时也沿用原工程，
  *     因为本次参考资料的 FreeRTOS tick 只有 1ms，不能测量 26us/70us 数据位。
  *
  * 串口参数：115200、8-N-1；上电 2s 后每 2s 输出一行温湿度。
  ******************************************************************************
  */

#include <stdint.h>

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "timers.h"
#include "freertos_bsp.h"

/* ============================ 用户可调参数 ============================ */

#define DHT11_PORT        GPIOE
#define DHT11_PIN         6U      /* PE6：DHT11 DATA（U16 的 2 脚，也引出到 JP4 的 E6） */
#define DHT11_START_MS    20U     /* 主机起始信号拉低时间：数据手册 18~30ms     */
#define DHT11_SAMPLE_MS   2000U   /* 采样周期：手册要求最小 2s                 */
#define UART_BAUDRATE     115200UL

#define DHT11_TASK_STACK  256U
#define DHT11_TASK_PRIO   3U
#define UART_TASK_STACK   256U
#define UART_TASK_PRIO    1U

/* ============================ 数据结构 ============================== */

typedef struct
{
    int ret;

    uint8_t data[ 5 ];
} Dht11Message_t;

/* ============================ 全局对象 ============================== */

static QueueHandle_t g_result_queue = NULL;
static TaskHandle_t  g_dht_task = NULL;
static TimerHandle_t g_dht_timer = NULL;

/* ============================ DHT11 底层 ============================ */

/**
  * @brief  DHT11 数据引脚切换为开漏输出，用于主机拉低起始信号。
  * @note   PE6 外部已有 4.7K 上拉，释放总线时切回输入（并打开内部上拉）。
  *         开漏输出：CNF=01，MODE=10（2MHz）。
  */
static void dht11_pin_output( void )
{
    volatile uint32_t * cr = &DHT11_PORT->CRL;
    uint32_t shift = ( DHT11_PIN & 0x07UL ) * 4UL;

    *cr = ( *cr & ~( 0xFUL << shift ) ) | ( 0x6UL << shift );
}

/**
  * @brief  DHT11 数据引脚释放总线并切换为输入。
  * @note   先置 ODR=1 释放总线/选择上拉，再切到 CNF=10、MODE=00。
  */
static void dht11_pin_input( void )
{
    volatile uint32_t * cr = &DHT11_PORT->CRL;
    uint32_t shift = ( DHT11_PIN & 0x07UL ) * 4UL;

    DHT11_PORT->BSRR = ( 1UL << DHT11_PIN );
    *cr = ( *cr & ~( 0xFUL << shift ) ) | ( 0x8UL << shift );
}

static uint8_t dht11_line_level( void )
{
    return ( uint8_t ) ( ( DHT11_PORT->IDR >> DHT11_PIN ) & 1UL );
}

/**
  * @brief  等待数据线变成指定电平，超时返回 -1。
  * @note   使用 DWT 周期计数器。FreeRTOS 接管 SysTick 后仍然可以用 DWT
  *         做微秒级测量，因为 DWT 是内核调试组件，与 SysTick 中断无关。
  */
static int dht11_wait_level( uint8_t level, uint32_t timeout_us )
{
    uint32_t start = bsp_dwt_cycles();
    uint32_t timeout_cycles = timeout_us * g_cycles_per_us;

    while( dht11_line_level() != level )
    {
        if( ( bsp_dwt_cycles() - start ) > timeout_cycles )
        {
            return -1;
        }
    }
    return 0;
}

/**
  * @brief  在临界区内完成响应信号和 40 位数据的读取。
  * @note   调用前总线已经释放，且已经进入 taskENTER_CRITICAL()。
  *         临界区会暂时屏蔽 SysTick/USART1 等低优先级中断，避免脉宽测量
  *         被中断拉长；DHT11 一次读取约 4~5ms。
  */
static int dht11_read_locked( uint8_t * out )
{
    uint8_t data[ 5 ] = { 0U, 0U, 0U, 0U, 0U };
    uint32_t start;
    uint32_t high_cycles;
    uint32_t i;

    /* 响应过程：低 83us -> 高 87us，然后进入数据位传输。 */
    if( dht11_wait_level( 0U, 1000UL ) != 0 )
    {
        return -1;
    }
    if( dht11_wait_level( 1U, 1000UL ) != 0 )
    {
        return -2;
    }
    if( dht11_wait_level( 0U, 1000UL ) != 0 )
    {
        return -3;
    }

    /* 连续读取 40 位，先读高位。 */
    for( i = 0UL; i < 40UL; i++ )
    {
        if( dht11_wait_level( 1U, 500UL ) != 0 )
        {
            return -4;
        }

        /* 高电平持续时间：约 26us 表示 0，约 70us 表示 1。 */
        start = bsp_dwt_cycles();
        if( dht11_wait_level( 0U, 500UL ) != 0 )
        {
            return -5;
        }
        high_cycles = bsp_dwt_cycles() - start;

        data[ i >> 3 ] = ( uint8_t ) ( data[ i >> 3 ] << 1 );
        if( high_cycles > ( 45UL * g_cycles_per_us ) )
        {
            data[ i >> 3 ] |= 0x01U;
        }
    }

    /* 校验：前 4 字节之和的低 8 位应等于第 5 字节。 */
    if( ( uint8_t ) ( data[ 0 ] + data[ 1 ] + data[ 2 ] + data[ 3 ] ) != data[ 4 ] )
    {
        return -6;
    }

    out[ 0 ] = data[ 0 ];
    out[ 1 ] = data[ 1 ];
    out[ 2 ] = data[ 2 ];
    out[ 3 ] = data[ 3 ];
    out[ 4 ] = data[ 4 ];
    return 0;
}

/**
  * @brief  读取一次 DHT11。
  * @note   起始信号的低电平用 vTaskDelay()，而不是旧版的 SysTick 轮询。
  */
static int dht11_read( uint8_t * out )
{
    int ret;

    /* 1. 主机发送起始信号：拉低 20ms（手册要求 18~30ms）。 */
    dht11_pin_output();
    DHT11_PORT->BRR = ( 1UL << DHT11_PIN );
    vTaskDelay( pdMS_TO_TICKS( DHT11_START_MS ) );

    /* 2. 进入临界区后释放总线，并一次性完成响应/40 位读取。 */
    taskENTER_CRITICAL();
    dht11_pin_input();
    ret = dht11_read_locked( out );
    taskEXIT_CRITICAL();

    return ret;
}

/* ============================ 打印格式 ============================== */

static void print_reading( const uint8_t d[ 5 ] )
{
    uint32_t h10 = ( uint32_t ) d[ 0 ] * 10UL + ( uint32_t ) d[ 1 ];
    uint32_t t_mag10 = ( uint32_t ) d[ 2 ] * 10UL + ( uint32_t ) ( d[ 3 ] & 0x7FU );
    uint8_t t_negative = ( ( d[ 3 ] & 0x80U ) != 0U ) ? 1U : 0U;

    bsp_usart1_send_string( "[DHT11] Temp: " );
    if( t_negative != 0U )
    {
        bsp_usart1_send_byte( ( uint8_t ) '-' );
    }
    bsp_usart1_send_u32( t_mag10 / 10UL );
    bsp_usart1_send_byte( ( uint8_t ) '.' );
    bsp_usart1_send_u32( t_mag10 % 10UL );
    bsp_usart1_send_string( " C, Humidity: " );
    bsp_usart1_send_u32( h10 / 10UL );
    bsp_usart1_send_byte( ( uint8_t ) '.' );
    bsp_usart1_send_u32( h10 % 10UL );
    bsp_usart1_send_string( " %RH\r\n" );
}

/* ============================ 任务 ================================== */

/*
 * 软件定时器回调运行在 FreeRTOS 定时器服务任务中，不能阻塞。
 * 这里只发一个任务通知，真正的 DHT11 读取放在 DHT11 任务里。
 */
static void sensor_timer_callback( TimerHandle_t xTimer )
{
    ( void ) xTimer;

    ( void ) xTaskNotifyGive( g_dht_task );
}

static void dht11_task( void * pvParameters )
{
    Dht11Message_t message;

    ( void ) pvParameters;

    /* 第一次通知在 2s 后到来，正好满足 DHT11 上电稳定时间。 */
    configASSERT( xTimerStart( g_dht_timer, 0 ) == pdPASS );

    for( ;; )
    {
        ( void ) ulTaskNotifyTake( pdTRUE, portMAX_DELAY );

        message.ret = dht11_read( message.data );
        ( void ) xQueueSend( g_result_queue, &message, portMAX_DELAY );
    }
}

static void uart_task( void * pvParameters )
{
    Dht11Message_t message;

    ( void ) pvParameters;

    bsp_usart1_send_string( "\r\n[DHT11] USART1 115200 8N1 ready, waiting for sensor...\r\n" );

    for( ;; )
    {
        if( xQueueReceive( g_result_queue, &message, portMAX_DELAY ) == pdTRUE )
        {
            if( message.ret == 0 )
            {
                print_reading( message.data );
            }
            else
            {
                bsp_usart1_send_string( "[DHT11] read error: " );
                bsp_usart1_send_i32( ( int32_t ) message.ret );
                bsp_usart1_send_string( "\r\n" );
            }
        }
    }
}

/* ============================ 主函数 ================================ */

int main( void )
{
    bsp_clock_init();
    bsp_dwt_init();
    bsp_usart1_init( UART_BAUDRATE );

    /* 打开 GPIOE 时钟，PE6 先置为输入（总线由 4.7K 上拉保持高电平）。 */
    RCC->APB2ENR |= RCC_APB2ENR_IOPEEN;
    dht11_pin_input();

    g_result_queue = xQueueCreate( 2U, sizeof( Dht11Message_t ) );
    configASSERT( g_result_queue != NULL );

    g_dht_timer = xTimerCreate( "dht11",
                                pdMS_TO_TICKS( DHT11_SAMPLE_MS ),
                                pdTRUE,
                                NULL,
                                sensor_timer_callback );
    configASSERT( g_dht_timer != NULL );

    configASSERT( xTaskCreate( uart_task,
                              "uart",
                              UART_TASK_STACK,
                              NULL,
                              UART_TASK_PRIO,
                              NULL ) == pdPASS );

    configASSERT( xTaskCreate( dht11_task,
                              "dht11",
                              DHT11_TASK_STACK,
                              NULL,
                              DHT11_TASK_PRIO,
                              &g_dht_task ) == pdPASS );

    vTaskStartScheduler();

    for( ;; )
    {
    }
}
