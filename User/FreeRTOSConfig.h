/*
 * FreeRTOS V9.0.0 配置文件
 *
 * 对应参考资料：
 *   - FreeRTOS_Reference_Manual_V9.0.0.pdf 第 7 章 Kernel Configuration
 *     （7.1 FreeRTOSConfig.h，第 322 页）
 *   - Mastering_the_FreeRTOS_Real_Time_Kernel 第 2 章 Heap Memory Management
 *     （Heap_4，第 32 页）
 *   - Using_the_FreeRTOS_Real_Time_Kernel-Cortex-M3_Edition 第 3 章
 *     Interrupt Management（中断优先级与 FromISR API）
 *
 * 说明：
 *   1. 本工程使用 V9.0.0 的 RVDS/ARM_CM3 移植（port.c）。
 *   2. 原裸机程序直接写 SysTick；使用 FreeRTOS 后，SysTick、PendSV、SVC
 *      由内核接管（Using the FreeRTOS Real Time Kernel，书内第 5 页）。
 *   3. STM32F103 有 4 位中断优先级，因此 USART1 中断优先级设为 11
 *      （数值越大优先级越低），这样它就可以安全调用 FromISR API。
 */

#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

#include <stdint.h>

/* 定义在 freertos_bsp.c 中。保留原工程 HSE 起振失败时退回 HSI 8MHz 的行为，
   所以 tick 时钟频率在运行期由实际系统时钟决定。 */
extern uint32_t g_sysclk_hz;

/* ----------------------------- 调度器 ----------------------------- */
#define configUSE_PREEMPTION                        1
#define configUSE_PORT_OPTIMISED_TASK_SELECTION     1
#define configUSE_TICKLESS_IDLE                     0

/* ----------------------------- 时钟/节拍 -------------------------- */
#define configCPU_CLOCK_HZ                          ( g_sysclk_hz )
#define configTICK_RATE_HZ                          ( ( TickType_t ) 1000 )
#define configUSE_16_BIT_TICKS                      0
#define configIDLE_SHOULD_YIELD                     1
#define configUSE_TIME_SLICING                      1

/* ----------------------------- 任务/内存 -------------------------- */
#define configMAX_PRIORITIES                        ( 5 )
#define configMINIMAL_STACK_SIZE                    ( ( unsigned short ) 128 )
#define configMAX_TASK_NAME_LEN                     ( 16 )
#define configSUPPORT_DYNAMIC_ALLOCATION            1
#define configSUPPORT_STATIC_ALLOCATION             0
#define configTOTAL_HEAP_SIZE                       ( ( size_t ) ( 17 * 1024 ) )
#define configUSE_TRACE_FACILITY                    0
#define configGENERATE_RUN_TIME_STATS               0

/* ----------------------------- 同步/通信 -------------------------- */
#define configUSE_TASK_NOTIFICATIONS                1
#define configUSE_MUTEXES                           0
#define configUSE_RECURSIVE_MUTEXES                 0
#define configUSE_COUNTING_SEMAPHORES               0
#define configUSE_QUEUE_SETS                        0
#define configENABLE_BACKWARD_COMPATIBILITY         1

/* ----------------------------- 软件定时器 ------------------------- */
#define configUSE_TIMERS                            1
#define configTIMER_TASK_PRIORITY                   ( 2 )
#define configTIMER_QUEUE_LENGTH                    10
#define configTIMER_TASK_STACK_DEPTH                256

/* ----------------------------- 内存/调试钩子 ---------------------- */
#define configUSE_IDLE_HOOK                         0
#define configUSE_TICK_HOOK                         0
#define configCHECK_FOR_STACK_OVERFLOW              2
#define configUSE_MALLOC_FAILED_HOOK                1
#define configUSE_CO_ROUTINES                       0
#define configMAX_CO_ROUTINE_PRIORITIES             2
#define configUSE_NEWLIB_REENTRANT                  0

/* Reference Manual 第 7 章：configASSERT()。失败时停在 vApplicationAssertFailed。 */
#define configASSERT( x )                                       \
    do {                                                        \
        if( ( x ) == 0 )                                        \
        {                                                       \
            vApplicationAssertFailed( __FILE__, __LINE__ );     \
        }                                                       \
    } while( 0 )

extern void vApplicationAssertFailed( const char * pcFile, uint32_t ulLine );

/* ----------------------------- API 开关 --------------------------- */
#define INCLUDE_vTaskPrioritySet                    1
#define INCLUDE_uxTaskPriorityGet                   1
#define INCLUDE_vTaskDelete                         0
#define INCLUDE_vTaskSuspend                        1
#define INCLUDE_vTaskDelayUntil                     1
#define INCLUDE_vTaskDelay                          1
#define INCLUDE_xTaskGetSchedulerState              1
#define INCLUDE_xTaskGetCurrentTaskHandle           1
#define INCLUDE_uxTaskGetStackHighWaterMark         1

/* ----------------------------- 中断优先级 ------------------------- */
/* STM32F103 的 NVIC 实现 4 位优先级。手册中的值已左移到高 4 位。 */
#define configPRIO_BITS                             4
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY     15
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY 11
#define configKERNEL_INTERRUPT_PRIORITY             \
    ( configLIBRARY_LOWEST_INTERRUPT_PRIORITY << ( 8 - configPRIO_BITS ) )
#define configMAX_SYSCALL_INTERRUPT_PRIORITY        \
    ( configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << ( 8 - configPRIO_BITS ) )

/* ----------------------------- 移植层中断入口映射 ------------------ */
/* 原工程的启动文件使用 CMSIS 的标准异常名；这里把 V9 移植层的三个处理函数
   映射到启动文件向量表里的名字。这样不需要修改原 startup_stm32f103.s。 */
#define vPortSVCHandler                             SVC_Handler
#define xPortPendSVHandler                          PendSV_Handler
#define xPortSysTickHandler                         SysTick_Handler

#endif /* FREERTOS_CONFIG_H */
