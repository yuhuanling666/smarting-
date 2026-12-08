;*******************************************************************************
;* File Name          : startup_stm32f103.s
;* Description        : STM32F103VE vector table for MDK-ARM (ARMASM syntax).
;*                      16 core exceptions + 60 peripheral interrupts = 76 entries.
;*                      Every handler except Reset_Handler is weak, so the user
;*                      can override any of them in C without editing this file.
;*******************************************************************************

Stack_Size      EQU     0x00000400

                AREA    STACK, NOINIT, READWRITE, ALIGN=3
Stack_Mem       SPACE   Stack_Size
__initial_sp

Heap_Size       EQU     0x00000000

                AREA    HEAP, NOINIT, READWRITE, ALIGN=3
__heap_base
Heap_Mem        SPACE   Heap_Size
__heap_limit

                PRESERVE8
                THUMB

; <h> Vector Table
                AREA    RESET, DATA, READONLY
                EXPORT  __Vectors
                EXPORT  __Vectors_End
                EXPORT  __Vectors_Size

__Vectors       DCD     __initial_sp               ; Stack top
                DCD     Reset_Handler              ; Reset
                DCD     NMI_Handler                ; NMI
                DCD     HardFault_Handler          ; Hard Fault
                DCD     MemManage_Handler          ; Memory Management Fault
                DCD     BusFault_Handler           ; Bus Fault
                DCD     UsageFault_Handler         ; Usage Fault
                DCD     0                          ; Reserved
                DCD     0                          ; Reserved
                DCD     0                          ; Reserved
                DCD     0                          ; Reserved
                DCD     SVC_Handler                ; SVCall
                DCD     DebugMon_Handler           ; Debug Monitor
                DCD     0                          ; Reserved
                DCD     PendSV_Handler             ; PendSV
                DCD     SysTick_Handler            ; SysTick
                DCD     WWDG_IRQHandler            ; IRQ 0
                DCD     PVD_IRQHandler             ; IRQ 1
                DCD     TAMPER_IRQHandler          ; IRQ 2
                DCD     RTC_IRQHandler             ; IRQ 3
                DCD     FLASH_IRQHandler           ; IRQ 4
                DCD     RCC_IRQHandler             ; IRQ 5
                DCD     EXTI0_IRQHandler           ; IRQ 6
                DCD     EXTI1_IRQHandler           ; IRQ 7
                DCD     EXTI2_IRQHandler           ; IRQ 8
                DCD     EXTI3_IRQHandler           ; IRQ 9
                DCD     EXTI4_IRQHandler           ; IRQ 10
                DCD     DMA1_Channel1_IRQHandler   ; IRQ 11
                DCD     DMA1_Channel2_IRQHandler   ; IRQ 12
                DCD     DMA1_Channel3_IRQHandler   ; IRQ 13
                DCD     DMA1_Channel4_IRQHandler   ; IRQ 14
                DCD     DMA1_Channel5_IRQHandler   ; IRQ 15
                DCD     DMA1_Channel6_IRQHandler   ; IRQ 16
                DCD     DMA1_Channel7_IRQHandler   ; IRQ 17
                DCD     ADC1_2_IRQHandler          ; IRQ 18
                DCD     USB_HP_CAN1_TX_IRQHandler  ; IRQ 19
                DCD     USB_LP_CAN1_RX0_IRQHandler ; IRQ 20
                DCD     CAN1_RX1_IRQHandler        ; IRQ 21
                DCD     CAN1_SCE_IRQHandler        ; IRQ 22
                DCD     EXTI9_5_IRQHandler         ; IRQ 23
                DCD     TIM1_BRK_IRQHandler        ; IRQ 24
                DCD     TIM1_UP_IRQHandler         ; IRQ 25
                DCD     TIM1_TRG_COM_IRQHandler    ; IRQ 26
                DCD     TIM1_CC_IRQHandler         ; IRQ 27
                DCD     TIM2_IRQHandler            ; IRQ 28
                DCD     TIM3_IRQHandler            ; IRQ 29
                DCD     TIM4_IRQHandler            ; IRQ 30
                DCD     I2C1_EV_IRQHandler         ; IRQ 31
                DCD     I2C1_ER_IRQHandler         ; IRQ 32
                DCD     I2C2_EV_IRQHandler         ; IRQ 33
                DCD     I2C2_ER_IRQHandler         ; IRQ 34
                DCD     SPI1_IRQHandler            ; IRQ 35
                DCD     SPI2_IRQHandler            ; IRQ 36
                DCD     USART1_IRQHandler          ; IRQ 37
                DCD     USART2_IRQHandler          ; IRQ 38
                DCD     USART3_IRQHandler          ; IRQ 39
                DCD     EXTI15_10_IRQHandler       ; IRQ 40
                DCD     RTCAlarm_IRQHandler        ; IRQ 41
                DCD     USBWakeUp_IRQHandler       ; IRQ 42
                DCD     TIM8_BRK_IRQHandler        ; IRQ 43
                DCD     TIM8_UP_IRQHandler         ; IRQ 44
                DCD     TIM8_TRG_COM_IRQHandler    ; IRQ 45
                DCD     TIM8_CC_IRQHandler         ; IRQ 46
                DCD     ADC3_IRQHandler            ; IRQ 47
                DCD     FSMC_IRQHandler            ; IRQ 48
                DCD     SDIO_IRQHandler            ; IRQ 49
                DCD     TIM5_IRQHandler            ; IRQ 50
                DCD     SPI3_IRQHandler            ; IRQ 51
                DCD     UART4_IRQHandler           ; IRQ 52
                DCD     UART5_IRQHandler           ; IRQ 53
                DCD     TIM6_IRQHandler            ; IRQ 54
                DCD     TIM7_IRQHandler            ; IRQ 55
                DCD     DMA2_Channel1_IRQHandler   ; IRQ 56
                DCD     DMA2_Channel2_IRQHandler   ; IRQ 57
                DCD     DMA2_Channel3_IRQHandler   ; IRQ 58
                DCD     DMA2_Channel4_5_IRQHandler ; IRQ 59
__Vectors_End

__Vectors_Size  EQU     __Vectors_End - __Vectors

                AREA    |.text|, CODE, READONLY

; Reset handler
Reset_Handler   PROC
                EXPORT  Reset_Handler             [WEAK]
                IMPORT  __main
                LDR     R0, =__main
                BX      R0
                ENDP

; Dummy exception / interrupt handlers (infinite loop, easy to spot in debugger)
NMI_Handler     PROC
                EXPORT  NMI_Handler               [WEAK]
                B       .
                ENDP

HardFault_Handler PROC
                EXPORT  HardFault_Handler         [WEAK]
                B       .
                ENDP

MemManage_Handler PROC
                EXPORT  MemManage_Handler         [WEAK]
                B       .
                ENDP

BusFault_Handler PROC
                EXPORT  BusFault_Handler          [WEAK]
                B       .
                ENDP

UsageFault_Handler PROC
                EXPORT  UsageFault_Handler        [WEAK]
                B       .
                ENDP

SVC_Handler     PROC
                EXPORT  SVC_Handler               [WEAK]
                B       .
                ENDP

DebugMon_Handler PROC
                EXPORT  DebugMon_Handler          [WEAK]
                B       .
                ENDP

PendSV_Handler  PROC
                EXPORT  PendSV_Handler            [WEAK]
                B       .
                ENDP

SysTick_Handler PROC
                EXPORT  SysTick_Handler           [WEAK]
                B       .
                ENDP

WWDG_IRQHandler PROC
                EXPORT  WWDG_IRQHandler           [WEAK]
                B       .
                ENDP

PVD_IRQHandler  PROC
                EXPORT  PVD_IRQHandler            [WEAK]
                B       .
                ENDP

TAMPER_IRQHandler PROC
                EXPORT  TAMPER_IRQHandler         [WEAK]
                B       .
                ENDP

RTC_IRQHandler  PROC
                EXPORT  RTC_IRQHandler            [WEAK]
                B       .
                ENDP

FLASH_IRQHandler PROC
                EXPORT  FLASH_IRQHandler          [WEAK]
                B       .
                ENDP

RCC_IRQHandler  PROC
                EXPORT  RCC_IRQHandler            [WEAK]
                B       .
                ENDP

EXTI0_IRQHandler PROC
                EXPORT  EXTI0_IRQHandler          [WEAK]
                B       .
                ENDP

EXTI1_IRQHandler PROC
                EXPORT  EXTI1_IRQHandler          [WEAK]
                B       .
                ENDP

EXTI2_IRQHandler PROC
                EXPORT  EXTI2_IRQHandler          [WEAK]
                B       .
                ENDP

EXTI3_IRQHandler PROC
                EXPORT  EXTI3_IRQHandler          [WEAK]
                B       .
                ENDP

EXTI4_IRQHandler PROC
                EXPORT  EXTI4_IRQHandler          [WEAK]
                B       .
                ENDP

DMA1_Channel1_IRQHandler PROC
                EXPORT  DMA1_Channel1_IRQHandler  [WEAK]
                B       .
                ENDP

DMA1_Channel2_IRQHandler PROC
                EXPORT  DMA1_Channel2_IRQHandler  [WEAK]
                B       .
                ENDP

DMA1_Channel3_IRQHandler PROC
                EXPORT  DMA1_Channel3_IRQHandler  [WEAK]
                B       .
                ENDP

DMA1_Channel4_IRQHandler PROC
                EXPORT  DMA1_Channel4_IRQHandler  [WEAK]
                B       .
                ENDP

DMA1_Channel5_IRQHandler PROC
                EXPORT  DMA1_Channel5_IRQHandler  [WEAK]
                B       .
                ENDP

DMA1_Channel6_IRQHandler PROC
                EXPORT  DMA1_Channel6_IRQHandler  [WEAK]
                B       .
                ENDP

DMA1_Channel7_IRQHandler PROC
                EXPORT  DMA1_Channel7_IRQHandler  [WEAK]
                B       .
                ENDP

ADC1_2_IRQHandler PROC
                EXPORT  ADC1_2_IRQHandler         [WEAK]
                B       .
                ENDP

USB_HP_CAN1_TX_IRQHandler PROC
                EXPORT  USB_HP_CAN1_TX_IRQHandler [WEAK]
                B       .
                ENDP

USB_LP_CAN1_RX0_IRQHandler PROC
                EXPORT  USB_LP_CAN1_RX0_IRQHandler [WEAK]
                B       .
                ENDP

CAN1_RX1_IRQHandler PROC
                EXPORT  CAN1_RX1_IRQHandler       [WEAK]
                B       .
                ENDP

CAN1_SCE_IRQHandler PROC
                EXPORT  CAN1_SCE_IRQHandler       [WEAK]
                B       .
                ENDP

EXTI9_5_IRQHandler PROC
                EXPORT  EXTI9_5_IRQHandler        [WEAK]
                B       .
                ENDP

TIM1_BRK_IRQHandler PROC
                EXPORT  TIM1_BRK_IRQHandler       [WEAK]
                B       .
                ENDP

TIM1_UP_IRQHandler PROC
                EXPORT  TIM1_UP_IRQHandler        [WEAK]
                B       .
                ENDP

TIM1_TRG_COM_IRQHandler PROC
                EXPORT  TIM1_TRG_COM_IRQHandler   [WEAK]
                B       .
                ENDP

TIM1_CC_IRQHandler PROC
                EXPORT  TIM1_CC_IRQHandler        [WEAK]
                B       .
                ENDP

TIM2_IRQHandler PROC
                EXPORT  TIM2_IRQHandler           [WEAK]
                B       .
                ENDP

TIM3_IRQHandler PROC
                EXPORT  TIM3_IRQHandler           [WEAK]
                B       .
                ENDP

TIM4_IRQHandler PROC
                EXPORT  TIM4_IRQHandler           [WEAK]
                B       .
                ENDP

I2C1_EV_IRQHandler PROC
                EXPORT  I2C1_EV_IRQHandler        [WEAK]
                B       .
                ENDP

I2C1_ER_IRQHandler PROC
                EXPORT  I2C1_ER_IRQHandler        [WEAK]
                B       .
                ENDP

I2C2_EV_IRQHandler PROC
                EXPORT  I2C2_EV_IRQHandler        [WEAK]
                B       .
                ENDP

I2C2_ER_IRQHandler PROC
                EXPORT  I2C2_ER_IRQHandler        [WEAK]
                B       .
                ENDP

SPI1_IRQHandler PROC
                EXPORT  SPI1_IRQHandler           [WEAK]
                B       .
                ENDP

SPI2_IRQHandler PROC
                EXPORT  SPI2_IRQHandler           [WEAK]
                B       .
                ENDP

USART1_IRQHandler PROC
                EXPORT  USART1_IRQHandler         [WEAK]
                B       .
                ENDP

USART2_IRQHandler PROC
                EXPORT  USART2_IRQHandler         [WEAK]
                B       .
                ENDP

USART3_IRQHandler PROC
                EXPORT  USART3_IRQHandler         [WEAK]
                B       .
                ENDP

EXTI15_10_IRQHandler PROC
                EXPORT  EXTI15_10_IRQHandler      [WEAK]
                B       .
                ENDP

RTCAlarm_IRQHandler PROC
                EXPORT  RTCAlarm_IRQHandler       [WEAK]
                B       .
                ENDP

USBWakeUp_IRQHandler PROC
                EXPORT  USBWakeUp_IRQHandler      [WEAK]
                B       .
                ENDP

TIM8_BRK_IRQHandler PROC
                EXPORT  TIM8_BRK_IRQHandler       [WEAK]
                B       .
                ENDP

TIM8_UP_IRQHandler PROC
                EXPORT  TIM8_UP_IRQHandler        [WEAK]
                B       .
                ENDP

TIM8_TRG_COM_IRQHandler PROC
                EXPORT  TIM8_TRG_COM_IRQHandler   [WEAK]
                B       .
                ENDP

TIM8_CC_IRQHandler PROC
                EXPORT  TIM8_CC_IRQHandler        [WEAK]
                B       .
                ENDP

ADC3_IRQHandler PROC
                EXPORT  ADC3_IRQHandler           [WEAK]
                B       .
                ENDP

FSMC_IRQHandler PROC
                EXPORT  FSMC_IRQHandler           [WEAK]
                B       .
                ENDP

SDIO_IRQHandler PROC
                EXPORT  SDIO_IRQHandler           [WEAK]
                B       .
                ENDP

TIM5_IRQHandler PROC
                EXPORT  TIM5_IRQHandler           [WEAK]
                B       .
                ENDP

SPI3_IRQHandler PROC
                EXPORT  SPI3_IRQHandler           [WEAK]
                B       .
                ENDP

UART4_IRQHandler PROC
                EXPORT  UART4_IRQHandler          [WEAK]
                B       .
                ENDP

UART5_IRQHandler PROC
                EXPORT  UART5_IRQHandler          [WEAK]
                B       .
                ENDP

TIM6_IRQHandler PROC
                EXPORT  TIM6_IRQHandler           [WEAK]
                B       .
                ENDP

TIM7_IRQHandler PROC
                EXPORT  TIM7_IRQHandler           [WEAK]
                B       .
                ENDP

DMA2_Channel1_IRQHandler PROC
                EXPORT  DMA2_Channel1_IRQHandler  [WEAK]
                B       .
                ENDP

DMA2_Channel2_IRQHandler PROC
                EXPORT  DMA2_Channel2_IRQHandler  [WEAK]
                B       .
                ENDP

DMA2_Channel3_IRQHandler PROC
                EXPORT  DMA2_Channel3_IRQHandler  [WEAK]
                B       .
                ENDP

DMA2_Channel4_5_IRQHandler PROC
                EXPORT  DMA2_Channel4_5_IRQHandler [WEAK]
                B       .
                ENDP

                ALIGN

;*******************************************************************************
; User Stack and Heap initialization
;*******************************************************************************
                IF      :DEF:__MICROLIB

                EXPORT  __initial_sp
                EXPORT  __heap_base
                EXPORT  __heap_limit

                ELSE

                IMPORT  __use_two_region_memory
                EXPORT  __user_initial_stackheap

__user_initial_stackheap
                LDR     R0, =Heap_Mem
                LDR     R1, =(Stack_Mem + Stack_Size)
                LDR     R2, =(Heap_Mem + Heap_Size)
                LDR     R3, =Stack_Mem
                BX      LR

                ALIGN

                ENDIF

                END
