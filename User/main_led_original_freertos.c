/**
  ******************************************************************************
  * @file    main_led_original_freertos.c
  * @brief   野火 STM32F103 指南者：RGB 三原色 -> 两两混色 -> 白色
  *          FreeRTOS 版本（保留原 main_led_original.c 不变）
  *
  * 旧版 main_led_original.c 在 show_color() 中用 delay_ms()（SysTick 轮询）
  * 等待。新版本把整段颜色序列放进一个 FreeRTOS 任务，延时改成
  * vTaskDelay()；SysTick 由 FreeRTOS 的 Cortex-M3 移植接管。
  *
  * 串口状态输出（本工程新增）：
 *   上电打印启动提示；每切换一种颜色时通过 USART1 打印一行
 *   “[LED_RGB] RED/GREEN/BLUE/YELLOW/CYAN/MAGENTA/WHITE”，
 *   便于在野火多功能调试助手中确认颜色循环正在运行。
 *
 * 参考资料：
  *   - FreeRTOS_Reference_Manual_V9.0.0.pdf：2.6 xTaskCreate()（p.32）、
  *     2.9 vTaskDelay()（p.46）
  *   - Mastering_the_FreeRTOS_Real_Time_Kernel：第 3 章任务管理
  ******************************************************************************
  */

#include <stdint.h>

#include "FreeRTOS.h"
#include "task.h"
#include "freertos_bsp.h"

/* ============================== 可调参数 ============================== */

#define SINGLE_ON_MS      1000U   /* 单色（红/绿/蓝）点亮时间，单位 ms       */
#define MIX_ON_MS         1200U   /* 两两混色点亮时间，单位 ms               */
#define WHITE_ON_MS       1500U   /* 一轮最后的白色（三色全亮）时间，单位 ms */

#define USART_BAUDRATE    115200UL
#define APP_TASK_STACK    256U
#define APP_TASK_PRIO     1U

/* ============================== 引脚定义 ============================== */

#define LED_R_PIN          5U
#define LED_G_PIN          0U
#define LED_B_PIN          1U

#define LED_R              ( 1UL << LED_R_PIN )
#define LED_G              ( 1UL << LED_G_PIN )
#define LED_B              ( 1UL << LED_B_PIN )
#define LED_ALL            ( LED_R | LED_G | LED_B )

/* ============================== LED 控制 ============================== */

static void led_init( void )
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;

    /* 先把 ODR 置 1，配置成输出的瞬间不会误亮。 */
    GPIOB->BSRR = LED_ALL;

    bsp_gpio_config_output( GPIOB, LED_R_PIN );
    bsp_gpio_config_output( GPIOB, LED_G_PIN );
    bsp_gpio_config_output( GPIOB, LED_B_PIN );

    GPIOB->BSRR = LED_ALL;
}

static void led_set( uint32_t on_mask )
{
    uint32_t on_bits;
    uint32_t off_bits;

    on_bits  = on_mask & LED_ALL;
    off_bits = ( ~on_mask ) & LED_ALL;

    GPIOB->BSRR = ( on_bits << 16 ) | off_bits;
}

static const char * led_color_name( uint32_t color_mask )
{
    switch( color_mask & LED_ALL )
    {
        case LED_R:
            return "RED";
        case LED_G:
            return "GREEN";
        case LED_B:
            return "BLUE";
        case LED_R | LED_G:
            return "YELLOW";
        case LED_G | LED_B:
            return "CYAN";
        case LED_B | LED_R:
            return "MAGENTA";
        case LED_ALL:
            return "WHITE";
        default:
            return "OFF";
    }
}

static void show_color( uint32_t color_mask, uint32_t on_ms )
{
    led_set( color_mask );

    /* 每次切换颜色打印一行，作为运行状态输出。 */
    bsp_usart1_send_string( "[LED_RGB] " );
    bsp_usart1_send_string( led_color_name( color_mask ) );
    bsp_usart1_send_string( "\r\n" );

    vTaskDelay( pdMS_TO_TICKS( on_ms ) );
}

/* ================================ 应用任务 ============================ */

static void led_task( void * pvParameters )
{
    ( void ) pvParameters;

    for( ;; )
    {
        show_color( LED_R, SINGLE_ON_MS );
        show_color( LED_G, SINGLE_ON_MS );
        show_color( LED_B, SINGLE_ON_MS );

        show_color( LED_R | LED_G, MIX_ON_MS );
        show_color( LED_G | LED_B, MIX_ON_MS );
        show_color( LED_B | LED_R, MIX_ON_MS );

        show_color( LED_ALL, WHITE_ON_MS );
    }
}

/* ================================ 主函数 ============================== */

int main( void )
{
    bsp_clock_init();
    bsp_usart1_init( USART_BAUDRATE );
    led_init();

    bsp_usart1_send_string( "[LED_RGB] FreeRTOS V9.0.0 started, UART 115200 8N1\r\n" );

    configASSERT( xTaskCreate( led_task,
                              "led",
                              APP_TASK_STACK,
                              NULL,
                              APP_TASK_PRIO,
                              NULL ) == pdPASS );

    vTaskStartScheduler();

    for( ;; )
    {
    }
}
