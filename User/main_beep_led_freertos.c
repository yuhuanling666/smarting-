/**
  ******************************************************************************
  * @file    main_beep_led_freertos.c
  * @brief   野火 STM32F103 指南者：蜂鸣器 + LED “两短一长”，重复 3 次
  *          FreeRTOS 版本（保留原 likai.c 不变）
  *
  * 旧版 likai.c 在主循环和 pattern_once() 中用 delay_ms()（SysTick 轮询）。
  * 新版本创建一个应用任务，把所有延时改成 vTaskDelay()，由 FreeRTOS 调度器
  * 在延时期间运行空闲任务；SysTick 则由 FreeRTOS 的 Cortex-M3 移植接管。
  *
  * 功能与旧版一致：上电先播放一遍，此后每按一次 K1 播放一遍
  * “两短一长 × 3”，播放期间不响应新按键。
  *
  * 串口状态输出（本工程新增）：
 *   上电打印启动提示，并由一个低优先级状态任务每 1s 打印一次
 *   “[BEEP_LED] running, state=idle/auto-demo/key-pattern”，
 *   用于在野火多功能调试助手中确认 FreeRTOS 任务正在运行。
 *
 * 参考资料：
  *   - FreeRTOS_Reference_Manual_V9.0.0.pdf：2.6 xTaskCreate()（p.32）、
  *     2.9 vTaskDelay()（p.46）、2.10 vTaskDelayUntil()（p.48）、
  *     INCLUDE_vTaskDelay（第 7 章）
  *   - Mastering_the_FreeRTOS_Real_Time_Kernel：第 3 章任务管理
  *     （含 vTaskDelay() 一节）
  ******************************************************************************
  */

#include <stdint.h>

#include "FreeRTOS.h"
#include "task.h"
#include "freertos_bsp.h"

/* ============================ 用户可调参数 ============================ */

#define LED_R_PIN          5U      /* PB5：红色 LED，低电平点亮                       */
#define BEEP_PIN           8U      /* PA8：蜂鸣器，高电平响                           */
#define KEY_PIN            0U      /* PA0：K1 按键，按下为高电平（4.7K 下拉）         */
#define BEEP_ENABLE        1       /* 1=蜂鸣器和 LED 同步；0=只要 LED 闪，不出声       */
#define AUTO_DEMO_ON_BOOT  1       /* 1=上电先自动响一遍；0=上电不响，只等按 K1        */

#define SHORT_ON_MS        200U    /* 短响/短亮的持续时间                             */
#define SHORT_OFF_MS       200U    /* 两声短响之间的间隔                              */
#define LONG_ON_MS         700U    /* 长响/长亮的持续时间（明显比短的长）             */
#define GROUP_OFF_MS       1200U   /* 一组（两短一长）结束后的停顿                    */
#define REPEAT_COUNT       3U      /* 整组重复次数：两短一长 × 3                      */
#define KEY_DEBOUNCE_MS    20U     /* 按键消抖时间                                    */

#define USART_BAUDRATE     115200UL
#define APP_TASK_STACK     256U
#define APP_TASK_PRIO      2U
#define STATUS_TASK_STACK  256U
#define STATUS_TASK_PRIO   1U

/* ============================ 运行状态 ================================ */

/* 只用于串口状态打印；uint8_t 的读写在 Cortex-M3 上是原子的。 */
#define PATTERN_STATE_IDLE  0U
#define PATTERN_STATE_AUTO  1U
#define PATTERN_STATE_KEY   2U

static volatile uint8_t g_pattern_state = PATTERN_STATE_IDLE;

/* ============================ 指示灯 / 蜂鸣器 ========================== */

static void led_on( void )      { GPIOB->BRR  = ( 1UL << LED_R_PIN ); }
static void led_off( void )     { GPIOB->BSRR = ( 1UL << LED_R_PIN ); }

#if ( BEEP_ENABLE )
static void beep_on( void )     { GPIOA->BSRR = ( 1UL << BEEP_PIN ); }
static void beep_off( void )    { GPIOA->BRR  = ( 1UL << BEEP_PIN ); }
#else
static void beep_on( void )     { }
static void beep_off( void )    { }
#endif

static uint8_t key_is_pressed( void )
{
    return ( ( GPIOA->IDR & ( 1UL << KEY_PIN ) ) != 0UL ) ? 1U : 0U;
}

static void delay_ms( uint32_t ms )
{
    if( ms > 0UL )
    {
        vTaskDelay( pdMS_TO_TICKS( ms ) );
    }
}

/* “两短一长”一组：短-停-短-停-长-长停。 */
static void pattern_once( void )
{
    led_on();  beep_on();
    delay_ms( SHORT_ON_MS );
    led_off(); beep_off();
    delay_ms( SHORT_OFF_MS );

    led_on();  beep_on();
    delay_ms( SHORT_ON_MS );
    led_off(); beep_off();
    delay_ms( SHORT_OFF_MS );

    led_on();  beep_on();
    delay_ms( LONG_ON_MS );
    led_off(); beep_off();
    delay_ms( GROUP_OFF_MS );
}

static void run_pattern( void )
{
    uint32_t i;

    for( i = 0U; i < REPEAT_COUNT; i++ )
    {
        pattern_once();
    }
}

/* ================================ 串口状态任务 ======================== */

static const char * pattern_state_name( uint8_t state )
{
    if( state == PATTERN_STATE_AUTO )
    {
        return "auto-demo";
    }
    if( state == PATTERN_STATE_KEY )
    {
        return "key-pattern";
    }
    return "idle";
}

/*
 * 低优先级状态/心跳任务：即使应用任务正在播放节奏，它在应用任务
 * vTaskDelay() 等待期间仍能运行，因此调试助手可以持续看到运行状态。
 * 全工程只有这个任务在调度器启动后访问 USART1，不需要互斥量。
 */
static void status_task( void * pvParameters )
{
    TickType_t last_wake;

    ( void ) pvParameters;

    last_wake = xTaskGetTickCount();

    for( ;; )
    {
        vTaskDelayUntil( &last_wake, pdMS_TO_TICKS( 1000U ) );

        bsp_usart1_send_string( "[BEEP_LED] running, state=" );
        bsp_usart1_send_string( pattern_state_name( g_pattern_state ) );
        bsp_usart1_send_string( "\r\n" );
    }
}

/* ================================ 应用任务 ============================ */

static void app_task( void * pvParameters )
{
    ( void ) pvParameters;

    /* 旧版 main() 中的上电静默 300ms 和自动演示。 */
    vTaskDelay( pdMS_TO_TICKS( 300U ) );

#if ( AUTO_DEMO_ON_BOOT )
    g_pattern_state = PATTERN_STATE_AUTO;
    run_pattern();
    g_pattern_state = PATTERN_STATE_IDLE;
#endif

    for( ;; )
    {
        if( key_is_pressed() != 0U )
        {
            /* 把旧版 delay_ms() 消抖改成让出 CPU 的 vTaskDelay()。 */
            vTaskDelay( pdMS_TO_TICKS( KEY_DEBOUNCE_MS ) );

            if( key_is_pressed() != 0U )
            {
                g_pattern_state = PATTERN_STATE_KEY;
                run_pattern();
                g_pattern_state = PATTERN_STATE_IDLE;

                /* 等松手，按住不会反复触发。 */
                while( key_is_pressed() != 0U )
                {
                    vTaskDelay( pdMS_TO_TICKS( 10U ) );
                }
            }
        }

        /* 不按 K1 时也周期让出 CPU，避免空循环占满。 */
        vTaskDelay( pdMS_TO_TICKS( 10U ) );
    }
}

/* ================================ 主函数 ============================== */

int main( void )
{
    bsp_clock_init();
    bsp_usart1_init( USART_BAUDRATE );

    RCC->APB2ENR |= ( RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN );

    bsp_gpio_config_output( GPIOB, LED_R_PIN );
    bsp_gpio_config_output( GPIOA, BEEP_PIN );
    bsp_gpio_config_input_pulldown( GPIOA, KEY_PIN );

    led_off();
    beep_off();

    /* 主函数在调度器启动前打印启动提示，之后由状态任务继续打印心跳。 */
    bsp_usart1_send_string( "[BEEP_LED] FreeRTOS V9.0.0 started, UART 115200 8N1\r\n" );

    configASSERT( xTaskCreate( status_task,
                              "status",
                              STATUS_TASK_STACK,
                              NULL,
                              STATUS_TASK_PRIO,
                              NULL ) == pdPASS );

    configASSERT( xTaskCreate( app_task,
                              "beep_led",
                              APP_TASK_STACK,
                              NULL,
                              APP_TASK_PRIO,
                              NULL ) == pdPASS );

    vTaskStartScheduler();

    for( ;; )
    {
    }
}
