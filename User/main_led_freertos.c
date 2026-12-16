/**
  ******************************************************************************
  * @file    main_led_freertos.c
  * @brief   野火 STM32F103 指南者：RGB 演示 + K1/K2 + USART1 回显
  *          FreeRTOS 版本（保留原 main_led.c 不变）
  *
  * 与旧版 main_led.c 的对应关系：
  *   - 旧版用 SysTick 10ms 中断完成“LED 序列 + 按键扫描 + 蜂鸣器节奏”；
  *     新版本把这段逻辑放到一个 10ms 周期的 UI 任务，用 vTaskDelayUntil()
  *     保持固定周期。SysTick 本身交给 FreeRTOS 作为系统 tick，不再写
  *     SysTick_Handler 的业务代码。
  *   - 旧版用全局标志 g_usart_cmd_led/g_usart_cmd_beep 在 ISR 和
  *     SysTick 之间传递命令；新版本用 FreeRTOS 队列把串口命令送给 UI 任务。
  *   - 旧版在 USART1 中断里直接发回最后一个字节；新版本只在中断里用
  *     二值信号量通知串口任务，由串口任务发送，符合“中断中不做耗时操作、
  *     把工作推迟到任务”的做法。
  *   - 旧版 / 新版都保留串口 '1'/'0' 命令和启动提示。
  *
  * 参考资料：
  *   - FreeRTOS_Reference_Manual_V9.0.0.pdf
  *       2.6 xTaskCreate()（p.32）、2.10 vTaskDelayUntil()（p.48）、
  *       3.3 xQueueCreate()（p.160）、3.16 xQueueReceive()（p.184）、
  *       3.23 xQueueSendFromISR()（p.200 起）、
  *       4.2 xSemaphoreCreateBinary()（p.210）、4.14 xSemaphoreGiveFromISR()（p.236）、
  *       4.16 xSemaphoreTake()（p.242）
  *   - Using_the_FreeRTOS_Real_Time_Kernel-Cortex-M3_Edition：第 1 章任务、
  *     第 2 章队列、第 3 章中断管理（书内第 81~110 页）
  *   - STM32F10xxx Cortex-M3 programming manual：4.3 NVIC、4.5 SysTick
  *
  * 注意：本版本让 FreeRTOS 使用 SysTick/PendSV/SVC；USART1 中断优先级必须
  *       不大于 11（本工程设为 configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY）。
  ******************************************************************************
  */

#include <stdint.h>

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "freertos_bsp.h"

/* ============================== 可调参数 ============================== */

#define SINGLE_ON_MS        1000U   /* 单色（红/绿/蓝）点亮时间，单位 ms       */
#define MIX_ON_MS           1200U   /* 两两混色点亮时间，单位 ms               */
#define WHITE_ON_MS         1500U   /* 一轮最后的白色（三色全亮）时间，单位 ms */

#define KEY_SCAN_MS           10U   /* UI 任务周期：按键扫描/LED 计时          */
#define KEY_DEBOUNCE_TICKS     2U   /* 连续 2 次扫描（约 20ms）确认状态稳定     */

#define BEEP_ON_MS           200U   /* K2 打开后每次响的时间，单位 ms          */
#define BEEP_OFF_MS          300U   /* 两次响声之间的停顿时间，单位 ms         */
#define BEEP_ON_TICKS        ( BEEP_ON_MS / KEY_SCAN_MS )
#define BEEP_OFF_TICKS       ( BEEP_OFF_MS / KEY_SCAN_MS )

#define USART_BAUD           115200UL
#define COMMAND_QUEUE_LENGTH 128U
#define UI_TASK_STACK        256U
#define UART_TASK_STACK      256U
#define UI_TASK_PRIO         2U
#define UART_TASK_PRIO       3U

/* ============================== 引脚定义 ============================== */

#define LED_R_PIN             5U    /* PB5，红色，低电平点亮                   */
#define LED_G_PIN             0U    /* PB0，绿色，低电平点亮                   */
#define LED_B_PIN             1U    /* PB1，蓝色，低电平点亮                   */

#define BEEP_PIN              8U    /* PA8，蜂鸣器，高电平响                   */
#define KEY1_PIN              0U    /* PA0，K1，按下为高电平                   */
#define KEY2_PIN             13U    /* PC13，K2，按下为高电平                  */

#define LED_R                 ( 1UL << LED_R_PIN )
#define LED_G                 ( 1UL << LED_G_PIN )
#define LED_B                 ( 1UL << LED_B_PIN )
#define LED_ALL               ( LED_R | LED_G | LED_B )

#define BEEP_MASK             ( 1UL << BEEP_PIN )
#define KEY1_MASK             ( 1UL << KEY1_PIN )
#define KEY2_MASK             ( 1UL << KEY2_PIN )

/* ============================== 全局状态 ============================== */

/* 下面这些状态只被 UI 任务访问，因此不需要互斥保护。 */
static uint8_t  g_led_enabled = 1U;
static uint32_t g_led_mask = 0U;
static uint8_t  g_led_seq_index = 0U;
static uint8_t  g_led_ticks_left = 0U;

static uint8_t  g_buzzer_on = 0U;
static uint8_t  g_beep_on_phase = 0U;
static uint16_t g_beep_ticks = 0U;

static uint8_t  g_key1_prev = 0U;
static uint8_t  g_key1_count = 0U;
static uint8_t  g_key2_prev = 0U;
static uint8_t  g_key2_count = 0U;

/* USART1 中断和串口任务共享。g_usart_last_byte 在给出信号量前写入。 */
static volatile uint8_t g_usart_last_byte = 0U;
static volatile uint8_t g_usart_have_last = 0U;

/* FreeRTOS 对象。 */
static QueueHandle_t g_command_queue = NULL;
static SemaphoreHandle_t g_echo_sem = NULL;

/* ============================== 外设初始化 ============================ */

static void led_init( void )
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;

    /* 先把 ODR 置 1，配置成输出的瞬间不会误亮。 */
    GPIOB->BSRR = LED_ALL;

    bsp_gpio_config_output( GPIOB, LED_R_PIN );
    bsp_gpio_config_output( GPIOB, LED_G_PIN );
    bsp_gpio_config_output( GPIOB, LED_B_PIN );

    GPIOB->BSRR = LED_ALL;
    g_led_mask = 0U;
}

static void buzzer_init( void )
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;

    GPIOA->BRR = BEEP_MASK;
    bsp_gpio_config_output( GPIOA, BEEP_PIN );
    GPIOA->BRR = BEEP_MASK;

    g_buzzer_on = 0U;
}

static void keys_init( void )
{
    RCC->APB2ENR |= ( RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPCEN );

    bsp_gpio_config_input_pulldown( GPIOA, KEY1_PIN );
    bsp_gpio_config_input_pulldown( GPIOC, KEY2_PIN );

    g_key1_prev  = 0U;
    g_key1_count = KEY_DEBOUNCE_TICKS;
    g_key2_prev  = 0U;
    g_key2_count = KEY_DEBOUNCE_TICKS;
}

/* ============================== LED 控制 ============================== */

static void led_set( uint32_t on_mask )
{
    uint32_t on_bits;
    uint32_t off_bits;

    on_bits  = on_mask & LED_ALL;
    off_bits = ( ~on_mask ) & LED_ALL;

    GPIOB->BSRR = ( on_bits << 16 ) | off_bits;
}

static void led_refresh( void )
{
    if( g_led_enabled != 0U )
    {
        led_set( g_led_mask );
    }
    else
    {
        led_set( 0UL );
    }
}

static void led_user_toggle( void )
{
    g_led_enabled = ( g_led_enabled != 0U ) ? 0U : 1U;
    led_refresh();
}

#define LED_SEQ_COUNT         7U

/* 与原来一致的循环顺序：红、绿、蓝、黄、青、紫、白。 */
static const uint32_t g_led_seq_masks[ LED_SEQ_COUNT ] =
{
    LED_R,
    LED_G,
    LED_B,
    LED_R | LED_G,
    LED_G | LED_B,
    LED_B | LED_R,
    LED_ALL
};

/* 每个阶段持续的 10ms 节拍数（1.0s=100、1.2s=120、1.5s=150）。 */
static const uint8_t g_led_seq_ticks[ LED_SEQ_COUNT ] =
{
    ( uint8_t ) ( SINGLE_ON_MS / KEY_SCAN_MS ),
    ( uint8_t ) ( SINGLE_ON_MS / KEY_SCAN_MS ),
    ( uint8_t ) ( SINGLE_ON_MS / KEY_SCAN_MS ),
    ( uint8_t ) ( MIX_ON_MS / KEY_SCAN_MS ),
    ( uint8_t ) ( MIX_ON_MS / KEY_SCAN_MS ),
    ( uint8_t ) ( MIX_ON_MS / KEY_SCAN_MS ),
    ( uint8_t ) ( WHITE_ON_MS / KEY_SCAN_MS )
};

static void led_sequence_init( void )
{
    g_led_seq_index = 0U;
    g_led_mask = g_led_seq_masks[ 0 ];
    g_led_ticks_left = g_led_seq_ticks[ 0 ];
    led_refresh();
}

static void led_sequence_tick( void )
{
    if( g_led_ticks_left > 0U )
    {
        g_led_ticks_left--;
    }

    if( g_led_ticks_left == 0U )
    {
        g_led_seq_index++;
        if( g_led_seq_index >= LED_SEQ_COUNT )
        {
            g_led_seq_index = 0U;
        }

        g_led_mask = g_led_seq_masks[ g_led_seq_index ];
        g_led_ticks_left = g_led_seq_ticks[ g_led_seq_index ];
        led_refresh();
    }
}

/* ============================= 蜂鸣器控制 ============================= */

static void buzzer_set( uint8_t on )
{
    if( on != 0U )
    {
        GPIOA->BSRR = BEEP_MASK;
    }
    else
    {
        GPIOA->BRR = BEEP_MASK;
    }
}

static void buzzer_user_toggle( void )
{
    if( g_buzzer_on == 0U )
    {
        g_buzzer_on = 1U;
        g_beep_on_phase = 1U;
        g_beep_ticks = BEEP_ON_TICKS;
        buzzer_set( 1U );
    }
    else
    {
        g_buzzer_on = 0U;
        g_beep_on_phase = 0U;
        g_beep_ticks = 0U;
        buzzer_set( 0U );
    }
}

/* ================================ 按键 ================================ */

static uint8_t key1_is_pressed( void )
{
    return ( ( GPIOA->IDR & KEY1_MASK ) != 0UL ) ? 1U : 0U;
}

static uint8_t key2_is_pressed( void )
{
    return ( ( GPIOC->IDR & KEY2_MASK ) != 0UL ) ? 1U : 0U;
}

static uint8_t key_update( uint8_t raw, uint8_t * prev, uint8_t * count )
{
    if( raw != *prev )
    {
        *prev = raw;
        *count = 0U;
        return 0U;
    }

    if( *count < KEY_DEBOUNCE_TICKS )
    {
        ( *count )++;
        if( ( *count == KEY_DEBOUNCE_TICKS ) && ( raw != 0U ) )
        {
            return 1U;
        }
    }

    return 0U;
}

/* ============================== UI 周期任务 =========================== */

/*
 * 对应旧版 SysTick_Handler() 里的 key_tick() + led_sequence_tick()。
 * 先处理队列中的串口命令（旧版是 g_usart_cmd_led/beep 标志），
 * 再扫描按键、推进蜂鸣器节奏，最后推进 LED 颜色序列。
 */
static void ui_tick( void )
{
    uint8_t command;
    BaseType_t have_command;

    do
    {
        have_command = xQueueReceive( g_command_queue, &command, 0 );
        if( have_command == pdTRUE )
        {
            if( command == ( uint8_t ) '1' )
            {
                led_user_toggle();
            }
            else if( command == ( uint8_t ) '0' )
            {
                buzzer_user_toggle();
            }
        }
    } while( have_command == pdTRUE );

    if( key_update( key1_is_pressed(), &g_key1_prev, &g_key1_count ) != 0U )
    {
        led_user_toggle();
    }

    if( key_update( key2_is_pressed(), &g_key2_prev, &g_key2_count ) != 0U )
    {
        buzzer_user_toggle();
    }

    if( g_buzzer_on != 0U )
    {
        if( g_beep_ticks > 0U )
        {
            g_beep_ticks--;
        }

        if( g_beep_ticks == 0U )
        {
            g_beep_on_phase = ( g_beep_on_phase != 0U ) ? 0U : 1U;
            buzzer_set( g_beep_on_phase );
            g_beep_ticks = ( g_beep_on_phase != 0U )
                         ? BEEP_ON_TICKS
                         : BEEP_OFF_TICKS;
        }
    }

    led_sequence_tick();
}

static void ui_task( void * pvParameters )
{
    TickType_t last_wake;
    const TickType_t period = pdMS_TO_TICKS( KEY_SCAN_MS );

    ( void ) pvParameters;

    last_wake = xTaskGetTickCount();

    for( ;; )
    {
        /* 用 vTaskDelayUntil 保持固定 10ms 周期，对应旧版的 SysTick 节拍。 */
        vTaskDelayUntil( &last_wake, period );
        ui_tick();
    }
}

/* ============================== 串口回显 ============================== */

static const char g_usart_banner[] =
    "Task06 USART1 RXNE interrupt echo\r\n"
    "Baud 115200 8-N-1, type a char, MCU echoes it back.\r\n"
    "KEY1 toggles LED, KEY2 toggles BEEP (task6 kept).\r\n";

static void uart_task( void * pvParameters )
{
    ( void ) pvParameters;

    bsp_usart1_send_string( g_usart_banner );

    /* 启动提示发完后再允许 RXNE/IDLE 中断，避免提示被当成接收数据。 */
    bsp_usart1_enable_rx_interrupts();

    for( ;; )
    {
        /* 中断只发信号量；真正的发送在这里完成。 */
        if( xSemaphoreTake( g_echo_sem, portMAX_DELAY ) == pdTRUE )
        {
            bsp_usart1_send_byte( g_usart_last_byte );
        }
    }
}

/*
 * USART1 中断服务程序：
 *   - 收到 '1'/'0' 时放入命令队列（FromISR 版本），由 UI 任务执行切换；
 *   - 收到一段数据的 IDLE 事件时，用二值信号量通知串口任务回显最后字节。
 * 该中断优先级设置为 11，允许调用 FromISR FreeRTOS API。
 */
void USART1_IRQHandler( void )
{
    BaseType_t higher_priority_task_woken = pdFALSE;
    uint32_t sr = USART1->SR;
    uint8_t rx_byte = 0U;
    uint8_t has_rx = 0U;

    if( ( sr & USART_SR_RXNE ) != 0UL )
    {
        rx_byte = ( uint8_t ) ( USART1->DR & 0xFFUL );
        has_rx = 1U;

        g_usart_last_byte = rx_byte;
        g_usart_have_last = 1U;

        if( ( rx_byte == ( uint8_t ) '1' ) || ( rx_byte == ( uint8_t ) '0' ) )
        {
            ( void ) xQueueSendFromISR( g_command_queue,
                                        &rx_byte,
                                        &higher_priority_task_woken );
        }
    }

    if( ( sr & USART_SR_IDLE ) != 0UL )
    {
        /* 没有新字节时，按“先读 SR 再读 DR”的顺序清除 IDLE 标志。 */
        if( has_rx == 0U )
        {
            ( void ) USART1->SR;
            ( void ) USART1->DR;
        }

        if( g_usart_have_last != 0U )
        {
            g_usart_have_last = 0U;
            ( void ) xSemaphoreGiveFromISR( g_echo_sem,
                                            &higher_priority_task_woken );
        }

        portYIELD_FROM_ISR( higher_priority_task_woken );
        return;
    }

    if( ( sr & USART_SR_ERRORS ) != 0UL )
    {
        /* 先读 SR 再读 DR，清除 ORE/NE/FE/PE 标志。 */
        ( void ) USART1->SR;
        ( void ) USART1->DR;
    }

    portYIELD_FROM_ISR( higher_priority_task_woken );
}

/* ================================ 主函数 ============================== */

int main( void )
{
    bsp_clock_init();
    bsp_nvic_priority_group_4();

    led_init();
    buzzer_init();
    keys_init();
    bsp_usart1_init( USART_BAUD );

    led_sequence_init();

    g_command_queue = xQueueCreate( COMMAND_QUEUE_LENGTH, sizeof( uint8_t ) );
    configASSERT( g_command_queue != NULL );

    g_echo_sem = xSemaphoreCreateBinary();
    configASSERT( g_echo_sem != NULL );

    /* USART1 中断使用 FromISR API，优先级不能高于 configMAX_SYSCALL_...。 */
    bsp_nvic_set_priority( BSP_USART1_IRQn,
                           configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY );
    bsp_nvic_enable_irq( BSP_USART1_IRQn );

    configASSERT( xTaskCreate( ui_task,
                              "ui",
                              UI_TASK_STACK,
                              NULL,
                              UI_TASK_PRIO,
                              NULL ) == pdPASS );

    configASSERT( xTaskCreate( uart_task,
                              "uart",
                              UART_TASK_STACK,
                              NULL,
                              UART_TASK_PRIO,
                              NULL ) == pdPASS );

    vTaskStartScheduler();

    for( ;; )
    {
    }
}
