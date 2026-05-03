/**
 ******************************************************************************
 * @file    main.c
 * @brief   ATP System v3.0 – STM32F407 @ 84 MHz (Advanced)
 *
 * Features:
 *   1. PLL clock       – HSI(16 MHz) -> PLL -> 84 MHz SYSCLK
 *   2. ADC DMA         – Double-buffer continuous sampling
 *   3. UART DMA        – Non-blocking TX with circular buffer
 *   4. Input Capture   – Wheel pulse speed measurement (TIM2)
 *   5. Flash Storage    – Parameters, fault log, journey records
 *   6. CAN Bus          – Train-wide communication @ 500 kbps
 *   7. Procedural Control – ATO mode with speed profiles
 *   8. IWDG             – Independent watchdog ~2 s timeout
 ******************************************************************************
 */

#include <stdint.h>
#include <string.h>
#include "stm32f407xx.h"
#include "atp.h"
#include "atp_types.h"
#include "flash.h"
#include "can.h"
#include "junction.h"

/* ================================================================
 * Globals
 * ================================================================ */
volatile uint32_t msTicks        = 0;
volatile uint32_t last_vigilance = 0;
volatile uint8_t  estop_active   = 0;
volatile uint8_t  rx_cmd         = 0;

/* DMA buffers */
volatile uint16_t adc_buffer[ADC_DMA_BUFFER_SIZE * 2];  /* Double buffer */
volatile uint8_t  adc_buffer_ready = 0;
volatile uint8_t  adc_buffer_index = 0;

/* UART TX DMA buffer */
volatile uint8_t  uart_tx_buffer[UART_TX_BUFFER_SIZE];
volatile uint16_t uart_tx_head = 0;
volatile uint16_t uart_tx_tail = 0;
volatile uint8_t  uart_tx_busy = 0;

/* Wheel speed from input capture */
volatile uint32_t wheel_pulse_count = 0;
volatile uint32_t wheel_period_us   = 0;
volatile uint32_t last_capture      = 0;

/* ATP Global State */
ATP_Global_t atp;
ATP_Params_t params;

/* ================================================================
 * SysTick Handler (1 ms)
 * ================================================================ */
void SysTick_Handler(void) { msTicks++; }

/* ================================================================
 * Forward Declarations
 * ================================================================ */
static void USART2_StartDmaTx(void);

/* ================================================================
 * DMA Handlers
 * ================================================================ */
void DMA2_Stream0_IRQHandler(void)  /* ADC DMA */
{
    if (DMA2->LISR & DMA_LISR_HTIF0) {
        DMA2->LIFCR = DMA_LIFCR_CHTIF0;
        adc_buffer_ready = 1;
        adc_buffer_index = 0;
    }
    if (DMA2->LISR & DMA_LISR_TCIF0) {
        DMA2->LIFCR = DMA_LIFCR_CTCIF0;
        adc_buffer_ready = 1;
        adc_buffer_index = ADC_DMA_BUFFER_SIZE;
    }
}

void DMA1_Stream6_IRQHandler(void)  /* USART2 TX DMA */
{
    if (DMA1->HISR & DMA_HISR_TCIF6) {
        DMA1->HIFCR = DMA_HIFCR_CTCIF6;
        uart_tx_busy = 0;

        /* Check if more data to send */
        if (uart_tx_head != uart_tx_tail) {
            USART2_StartDmaTx();
        }
    }
}

/* ================================================================
 * EXTI Handlers
 * ================================================================ */
void EXTI0_IRQHandler(void)  /* PA0 - E-Stop */
{
    if (EXTI->PR & (1U << 0)) {
        EXTI->PR = (1U << 0);
        estop_active = 1;

        /* Log fault */
        Fault_Log_Entry_t fault = {
            .timestamp_ms = msTicks,
            .odometer_m   = atp.odometer_m,
            .speed_kmh    = (uint16_t)atp.speed_kmh,
            .fault_type   = FAULT_ESTOP_BUTTON,
            .atp_state    = atp.atp_state
        };
        Flash_LogFault(&fault);
    }
}

void EXTI1_IRQHandler(void)  /* PB1 - Vigilance */
{
    if (EXTI->PR & (1U << 1)) {
        EXTI->PR = (1U << 1);
        last_vigilance = msTicks;
        atp.vigilance_ok = 1;
    }
}

/* ================================================================
 * USART2 RX Interrupt
 * ================================================================ */
void USART2_IRQHandler(void)
{
    if (USART2->SR & USART_SR_RXNE) {
        rx_cmd = (uint8_t)(USART2->DR & 0xFFU);
    }
}

/* ================================================================
 * TIM2 Capture Interrupt (Wheel Speed)
 * ================================================================ */
void TIM2_IRQHandler(void)
{
    if (TIM2->SR & TIM_SR_CC1IF) {
        uint32_t capture = TIM2->CCR1;

        if (last_capture != 0) {
            uint32_t period = capture - last_capture;
            if (period < 1000000U) {  /* Filter noise */
                wheel_period_us = period;
            }
        }
        last_capture = capture;
        wheel_pulse_count++;
    }
    TIM2->SR = 0;
}

/* ================================================================
 * System Clock: HSI -> PLL -> 84 MHz
 * ================================================================ */
static void SystemClock_Config(void)
{
    RCC->CR |= RCC_CR_HSION;
    while (!(RCC->CR & RCC_CR_HSIRDY));

    FLASH->ACR = FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN | 2U;

    RCC->PLLCFGR = (  8U <<  0)
                 | (168U <<  6)
                 | (  1U << 16)
                 | (  7U << 24)
                 | (  0U << 22);

    RCC->CFGR = (4U << 10);

    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY));

    RCC->CFGR |= (2U << 0);
    while (((RCC->CFGR >> 2) & 3U) != 2U);
}

/* ================================================================
 * USART2 DMA TX Start
 * ================================================================ */
static void USART2_StartDmaTx(void)
{
    uint16_t len = (uart_tx_head >= uart_tx_tail) ?
                   (uart_tx_head - uart_tx_tail) :
                   (UART_TX_BUFFER_SIZE - uart_tx_tail);

    if (len == 0) return;

    if (len > 128) len = 128;  /* Max burst */

    DMA1_Stream6->PAR  = (uint32_t)&USART2->DR;
    DMA1_Stream6->M0AR = (uint32_t)&uart_tx_buffer[uart_tx_tail];
    DMA1_Stream6->NDTR = len;
    DMA1_Stream6->CR  |= DMA_SxCR_EN;

    uart_tx_tail = (uart_tx_tail + len) % UART_TX_BUFFER_SIZE;
    uart_tx_busy = 1;
}

/* ================================================================
 * UART Print (DMA buffered)
 * ================================================================ */
static void uart_print_dma(const char *s)
{
    while (*s) {
        uint16_t next = (uart_tx_head + 1) % UART_TX_BUFFER_SIZE;
        if (next == uart_tx_tail) break;  /* Buffer full */

        uart_tx_buffer[uart_tx_head] = (uint8_t)*s++;
        uart_tx_head = next;
    }

    if (!uart_tx_busy) {
        USART2_StartDmaTx();
    }
}

/* ================================================================
 * UART Print Polling (for initialization)
 * ================================================================ */
static void uart_char(char c)
{
    while (!(USART2->SR & USART_SR_TXE));
    USART2->DR = (uint8_t)c;
}

static void uart_print(const char *s)
{
    while (*s) uart_char(*s++);
}

static void __attribute__((unused)) uart_uint(uint32_t n)
{
    if (n == 0) { uart_char('0'); return; }
    char buf[10];
    int8_t i = 0;
    while (n > 0) { buf[i++] = '0' + (char)(n % 10); n /= 10; }
    while (--i >= 0) uart_char(buf[i]);
}

/* ================================================================
 * USART2 + DMA TX Init
 * ================================================================ */
static void USART2_Init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;

    GPIOA->MODER  &= ~((3U << 4) | (3U << 6));
    GPIOA->MODER  |=  ((2U << 4) | (2U << 6));
    GPIOA->AFR[0] |=  ((7U << 8) | (7U << 12));

    USART2->BRR = 0x1117U;
    USART2->CR3 |= USART_CR3_DMAT;
    USART2->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE | USART_CR1_UE;

    /* DMA1 Stream6 for USART2 TX */
    RCC->AHB1ENR |= RCC_AHB1ENR_DMA1EN;
    DMA1_Stream6->CR = (4U << 25)     /* Channel 4 */
                     | DMA_SxCR_MINC
                     | DMA_SxCR_DIR_0
                     | DMA_SxCR_TCIE;
    NVIC_EnableIRQ(DMA1_Stream6_IRQn);

    NVIC_EnableIRQ(USART2_IRQn);
}

/* ================================================================
 * ADC1 + DMA Init (Double Buffer)
 * ================================================================ */
static void ADC1_Init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_DMA2EN;

    /* PA1 -> Analog */
    GPIOA->MODER &= ~(3U << 2);
    GPIOA->MODER |=  (3U << 2);

    /* DMA2 Stream0 for ADC1 */
    DMA2_Stream0->PAR  = (uint32_t)&ADC1->DR;
    DMA2_Stream0->M0AR = (uint32_t)adc_buffer;
    DMA2_Stream0->NDTR = ADC_DMA_BUFFER_SIZE * 2;
    DMA2_Stream0->CR = DMA_SxCR_MINC
                     | DMA_SxCR_CIRC
                     | DMA_SxCR_HTIE
                     | DMA_SxCR_TCIE
                     | (0U << 25);  /* Channel 0 */

    DMA2_Stream0->CR |= DMA_SxCR_EN;
    NVIC_EnableIRQ(DMA2_Stream0_IRQn);

    ADC1->SQR1 = 0;
    ADC1->SQR3 = 1;  /* Channel 1 */
    ADC1->CR2 |= ADC_CR2_DMA | ADC_CR2_DDS | ADC_CR2_ADON;

    for (volatile uint32_t i = 0; i < 1000; i++);

    ADC1->CR2 |= ADC_CR2_SWSTART;
}

/* ================================================================
 * Get Filtered Speed from DMA Buffer
 * ================================================================ */
static uint32_t ADC_GetFilteredSpeed(void)
{
    uint8_t start = adc_buffer_index;
    uint32_t sum = 0;

    for (uint8_t i = 0; i < ADC_DMA_BUFFER_SIZE; i++) {
        sum += adc_buffer[start + i];
    }

    return (sum / ADC_DMA_BUFFER_SIZE) * SPEED_MAX_KMH / 4095U;
}

/* ================================================================
 * TIM2 Input Capture Init (Wheel Speed)
 * ================================================================ */
static void TIM2_IC_Init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;

    /* PA0 as input (alternate) - TIM2 CH1 */
    GPIOA->MODER &= ~(3U << 0);
    GPIOA->MODER |=  (2U << 0);
    GPIOA->AFR[0] |= (1U << 0);  /* AF1 = TIM2 */

    TIM2->PSC = 83;  /* 1 MHz clock (1 us resolution) */
    TIM2->ARR = 0xFFFFFFFF;

    TIM2->CCMR1 = (1U << 0)    /* CC1 input, IC1 mapped to TI1 */
                | (0U << 4)    /* No prescaler */
                | (0U << 2);   /* Rising edge */

    TIM2->CCER = TIM_CCER_CC1E | TIM_CCER_CC1P;
    TIM2->DIER = TIM_DIER_CC1IE;

    TIM2->CR1 |= TIM_CR1_CEN;
    NVIC_EnableIRQ(TIM2_IRQn);
}

/* ================================================================
 * Calculate Wheel Speed (km/h)
 * ================================================================ */
static uint32_t Wheel_GetSpeed(void)
{
    if (wheel_period_us == 0 || wheel_period_us > 1000000U) {
        return 0;
    }

    /* Speed = (3600 km/h / period_us) * (1 us / pulse) / pulses_per_km
       Simplified: (3600 * 1000) / period_us / pulses_per_km */
    uint32_t pulse_freq_hz = 1000000U / wheel_period_us;
    uint32_t speed = (pulse_freq_hz * 3600U) / WHEEL_PULSES_PER_KM;

    return speed;
}

/* ================================================================
 * Brake PWM Init (TIM4)
 * ================================================================ */
static void Brake_Init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_TIM4EN;
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIODEN;

    GPIOD->MODER &= ~(3U << 24);
    GPIOD->MODER |=  (2U << 24);
    GPIOD->AFR[1] |= (2U << 16);

    TIM4->PSC = 83U;
    TIM4->ARR = 999U;
    TIM4->CCR1 = 0U;
    TIM4->CCMR1 = (6U << 4) | (1U << 3);
    TIM4->CCER |= TIM_CCER_CC1E;
    TIM4->CR1 |= TIM_CR1_CEN;
}

/* ================================================================
 * Set Brake PWM (direct %)
 * ================================================================ */
static void Brake_Set(uint8_t pct)
{
    if (pct > 100) pct = 100;
    TIM4->CCR1 = pct * 10U;
}

/* ================================================================
 * IWDG Init
 * ================================================================ */
static void IWDG_Init(void)
{
    IWDG->KR  = 0x5555U;
    IWDG->PR  = 4U;
    IWDG->RLR = 999U;
    while (IWDG->SR);
    IWDG->KR  = 0xAAAAU;
    IWDG->KR  = 0xCCCCU;
}

/* ================================================================
 * GPIO & EXTI Init
 * ================================================================ */
static void GPIO_EXTI_Init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIODEN | RCC_AHB1ENR_GPIOBEN
                  | RCC_AHB1ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;

    /* PD12-PD15 LEDs */
    GPIOD->MODER &= ~(0xFFU << 24);
    GPIOD->MODER |=  (0x55U << 24);

    /* PB0 - Red signal (pull-up) */
    GPIOB->MODER &= ~(3U << 0);
    GPIOB->PUPDR &= ~(3U << 0);
    GPIOB->PUPDR |=  (1U << 0);

    /* PB1 - Vigilance (pull-up, EXTI1) */
    GPIOB->MODER &= ~(3U << 2);
    GPIOB->PUPDR &= ~(3U << 2);
    GPIOB->PUPDR |=  (1U << 2);
    SYSCFG->EXTICR[0] |= (1U << 4);
    EXTI->FTSR |= (1U << 1);
    EXTI->IMR  |= (1U << 1);
    NVIC_EnableIRQ(EXTI1_IRQn);

    /* PA0 - E-Stop (pull-down, EXTI0) */
    GPIOA->MODER &= ~(3U << 0);
    GPIOA->PUPDR &= ~(3U << 0);
    GPIOA->PUPDR |=  (2U << 0);
    EXTI->RTSR |= (1U << 0);
    EXTI->IMR  |= (1U << 0);
    NVIC_EnableIRQ(EXTI0_IRQn);
}

/* ================================================================
 * Procedural Control Update
 * ================================================================ */
static void Procedural_Update(void)
{
    int16_t speed_diff = (int16_t)atp.target_kmh - (int16_t)atp.speed_kmh;
    uint16_t accel_limit = params.accel_rate;
    uint16_t decel_limit = params.decel_rate;

    switch (atp.proc_state) {
        case PROC_IDLE:
            if (atp.target_kmh > 0 && !estop_active) {
                atp.proc_state = PROC_ACCEL;
            }
            break;

        case PROC_ACCEL:
            if (speed_diff > (int16_t)accel_limit) {
                atp.target_kmh = atp.speed_kmh + accel_limit;
            }
            if (speed_diff <= 0) {
                atp.proc_state = PROC_CRUISE;
            }
            break;

        case PROC_CRUISE:
            if (speed_diff < -(int16_t)decel_limit) {
                atp.proc_state = PROC_BRAKE;
            }
            if (atp.speed_kmh < atp.target_kmh - params.coast_tolerance) {
                atp.proc_state = PROC_ACCEL;
            }
            if (atp.speed_kmh > atp.target_kmh + params.coast_tolerance) {
                atp.proc_state = PROC_BRAKE;
            }
            /* Check for coasting */
            if (atp.speed_kmh >= atp.target_kmh - params.coast_tolerance &&
                atp.speed_kmh <= atp.target_kmh + params.coast_tolerance) {
                atp.proc_state = PROC_COAST;
            }
            break;

        case PROC_COAST:
            if (atp.speed_kmh < atp.target_kmh - params.coast_tolerance) {
                atp.proc_state = PROC_ACCEL;
            }
            if (atp.speed_kmh > atp.target_kmh + params.coast_tolerance) {
                atp.proc_state = PROC_BRAKE;
            }
            break;

        case PROC_BRAKE:
            if (speed_diff < -(int16_t)decel_limit) {
                atp.target_kmh = atp.speed_kmh - decel_limit;
            }
            if (speed_diff >= 0) {
                atp.proc_state = PROC_CRUISE;
            }
            if (atp.speed_kmh < 5U) {
                atp.proc_state = PROC_STOPPING;
            }
            break;

        case PROC_STOPPING:
            atp.target_kmh = 0;
            if (atp.speed_kmh == 0) {
                atp.proc_state = PROC_IDLE;
            }
            break;

        case PROC_ESTOP:
            /* Stay in estop until reset */
            break;
    }
}

/* ================================================================
 * CAN Process Messages
 * ================================================================ */
static void CAN_Process(void)
{
    CAN_Message_t msg;

    while (CAN_RxAvailable()) {
        if (CAN_Receive(&msg) == 0) {
            /* Check for wayside signal */
            if ((msg.id & 0x1FFFFFF8U) == (CAN_ID_WAYSIDE_SIGNAL & 0x1FFFFFF8U)) {
                atp.signal = (Signal_Aspect_t)msg.data[0];
            }

            /* Check for ATP command */
            CAN_ATP_Command_t cmd;
            if (CAN_ParseCommand(&msg, &cmd) == 0) {
                switch (cmd.command) {
                    case 'R': case 'r':
                        if (estop_active) {
                            estop_active = 0;
                            atp.proc_state = PROC_IDLE;
                            uart_print_dma("[CAN] E-Stop RESET\r\n");
                        }
                        break;
                    case 'A': case 'a':
                        last_vigilance = msTicks;
                        atp.vigilance_ok = 1;
                        uart_print_dma("[CAN] Vigilance ACK\r\n");
                        break;
                    case 'T': case 't':
                        atp.target_kmh = cmd.target_speed;
                        uart_print_dma("[CAN] Target speed set\r\n");
                        break;
                }
            }
        }
    }
}

/* ================================================================
 * LED Update
 * ================================================================ */
static void LED_Update(void)
{
    uint16_t led_pattern = 0;

    switch (atp.atp_state) {
        case ATP_NORMAL:
            led_pattern = (1U << 15);  /* Blue */
            break;
        case ATP_WARNING:
            led_pattern = (1U << 13);  /* Orange */
            break;
        case ATP_SERVICE_BRAKE:
            led_pattern = (1U << 14);  /* Red (blinking handled elsewhere) */
            break;
        case ATP_STOP:
            led_pattern = 0xFU << 12;  /* All on */
            break;
        case ATP_EMERGENCY_BRAKE:
            led_pattern = (1U << 14);  /* Red steady */
            break;
    }

    GPIOD->ODR = (GPIOD->ODR & ~(0xFU << 12)) | led_pattern;
}

/* ================================================================
 * Main
 * ================================================================ */
int main(void)
{
    SystemClock_Config();
    SysTick_Config(84000U);

    GPIO_EXTI_Init();
    USART2_Init();
    ADC1_Init();
    TIM2_IC_Init();
    Brake_Init();
    IWDG_Init();

    /* Initialize junction indicator */
    Junction_Init();

    /* Initialize storage and CAN */
    Flash_Init();
    Flash_ReadParams(&params);
    CAN_Init(params.node_address);

    /* Initialize ATP state */
    atp = (ATP_Global_t){0};
    atp.last_vigilance_ms = msTicks;
    atp.target_kmh = 0;
    atp.proc_state = PROC_IDLE;

    uart_print("\r\n=== ATP System v3.0 [84 MHz] ===\r\n");
    uart_print("DMA ADC | DMA UART | CAN | Flash | ATO\r\n");
    uart_print("Commands: R=Reset  A=Ack  S=Status  T=Target  P=Params\r\n\r\n");

    static const char * const state_name[] = {
        "NORMAL", "WARNING", "SERVICE", "STOP", "EMERGENCY"
    };
    static const char * const proc_name[] = {
        "IDLE", "ACCEL", "CRUISE", "COAST", "BRAKE", "STOPPING", "ESTOP"
    };

    ATP_State_t prev_state = ATP_NORMAL;
    ATP_Procedural_t prev_proc = PROC_IDLE;
    uint32_t prev_speed = 0;
    uint32_t odo_fixed = 0;

    while (1)
    {
        /* 1. Get speed (ADC + Wheel sensor fusion) */
        uint32_t adc_speed = ADC_GetFilteredSpeed();
        uint32_t wheel_speed = Wheel_GetSpeed();

        /* Use wheel speed if valid, otherwise ADC */
        atp.speed_kmh = (wheel_speed > 0 && wheel_speed < SPEED_MAX_KMH) ?
                        wheel_speed : adc_speed;

        /* 2. Speed trend */
        if (atp.speed_kmh > prev_speed + 2U) atp.trend = TREND_ACCEL;
        else if (atp.speed_kmh + 2U < prev_speed) atp.trend = TREND_DECEL;
        else atp.trend = TREND_STEADY;
        prev_speed = atp.speed_kmh;

        /* 3. Odometer */
        odo_fixed += atp.speed_kmh;
        atp.odometer_m = odo_fixed / 36U;

        /* 4. Track journey */
        if (atp.speed_kmh > atp.journey_max_speed) {
            atp.journey_max_speed = atp.speed_kmh;
        }

        /* 5. Signal & vigilance */
        uint8_t red_signal = !(GPIOB->IDR & GPIO_IDR_ID0);
        uint8_t vigilance_fail = ((msTicks - atp.last_vigilance_ms) > params.vigilance_timeout_ms);

        atp.vigilance_ok = !vigilance_fail;

        /* Update signal aspect from physical input */
        if (red_signal) {
            atp.signal = SIGNAL_STOP;
        } else if (atp.signal == SIGNAL_STOP) {
            atp.signal = SIGNAL_CLEAR;
        }

        /* Check for approaching junction */
        if (Junction_IsApproaching(atp.odometer_m)) {
            /* Approaching junction - set indicator */
            Junction_SetRoute(1); /* Default to diverging route */
            Junction_UpdateIndicators();
        }

        /* 6. Process UART commands */

        /* 6. Process UART commands */
        uint8_t cmd = rx_cmd;
        if (cmd) {
            rx_cmd = 0;
            switch (cmd) {
                case 'R': case 'r':
                    if (estop_active) {
                        estop_active = 0;
                        atp.proc_state = PROC_IDLE;
                        uart_print_dma("[CMD] E-Stop RESET\r\n");
                    }
                    break;
                case 'A': case 'a':
                    atp.last_vigilance_ms = msTicks;
                    atp.vigilance_ok = 1;
                    uart_print_dma("[CMD] Vigilance ACK\r\n");
                    break;
                case 'S': case 's':
                    /* Status report */
                    uart_print_dma("[STATUS] Speed=");
                    /* ... truncated for brevity, would use snprintf */
                    break;
                case 'P': case 'p':
                    uart_print_dma("[PARAMS] Warning=");
                    uart_print_dma((params.speed_warning == SPEED_WARNING_DEFAULT) ? "default" : "custom");
                    break;
            }
        }

        /* 7. Process CAN messages */
        CAN_Process();

        /* 8. ATP Safety State Machine */
        if (estop_active) {
            atp.atp_state = ATP_STOP;
            atp.proc_state = PROC_ESTOP;
        } else if (atp.signal >= SIGNAL_STOP || vigilance_fail) {
            atp.atp_state = ATP_EMERGENCY_BRAKE;
            if (!atp.fault_active) {
                atp.fault_active = 1;
                atp.last_fault = (atp.signal >= SIGNAL_STOP) ? FAULT_RED_SIGNAL : FAULT_VIGILANCE_FAIL;

                Fault_Log_Entry_t fault = {
                    .timestamp_ms = msTicks,
                    .odometer_m = atp.odometer_m,
                    .speed_kmh = (uint16_t)atp.speed_kmh,
                    .fault_type = atp.last_fault,
                    .atp_state = atp.atp_state
                };
                Flash_LogFault(&fault);
                CAN_SendFault(params.node_address, atp.last_fault, msTicks);
            }
        } else if (atp.speed_kmh > params.speed_emergency) {
            atp.atp_state = ATP_EMERGENCY_BRAKE;
            if (!atp.fault_active) {
                atp.fault_active = 1;
                atp.last_fault = FAULT_OVERSPEED;

                Fault_Log_Entry_t fault = {
                    .timestamp_ms = msTicks,
                    .odometer_m = atp.odometer_m,
                    .speed_kmh = (uint16_t)atp.speed_kmh,
                    .fault_type = FAULT_OVERSPEED,
                    .atp_state = atp.atp_state
                };
                Flash_LogFault(&fault);
                CAN_SendFault(params.node_address, FAULT_OVERSPEED, msTicks);
            }
        } else if (atp.speed_kmh > params.speed_service) {
            atp.atp_state = ATP_SERVICE_BRAKE;
        } else if (atp.speed_kmh > params.speed_warning) {
            atp.atp_state = ATP_WARNING;
            atp.fault_active = 0;
        } else {
            atp.atp_state = ATP_NORMAL;
            atp.fault_active = 0;
        }

        /* 9. Procedural Control */
        if (atp.atp_state == ATP_NORMAL || atp.atp_state == ATP_WARNING) {
            Procedural_Update();
        }

        /* 10. Brake Control */
        uint8_t brake_pct = 0;
        switch (atp.atp_state) {
            case ATP_STOP:
            case ATP_EMERGENCY_BRAKE:
                brake_pct = 100;
                break;
            case ATP_SERVICE_BRAKE:
                brake_pct = 50;
                break;
            default:
                /* Procedural braking */
                if (atp.proc_state == PROC_BRAKE || atp.proc_state == PROC_STOPPING) {
                    brake_pct = 30;
                }
                break;
        }
        Brake_Set(brake_pct);

        /* 11. LED Update */
        LED_Update();

        /* 12. Log state changes */
        if (atp.atp_state != prev_state || atp.proc_state != prev_proc) {
            uart_print_dma("[T=");
            /* ... timestamp and state log */
            uart_print_dma("] ");
            uart_print_dma(state_name[atp.atp_state]);
            uart_print_dma(" ");
            uart_print_dma(proc_name[atp.proc_state]);
            uart_print_dma("\r\n");

            prev_state = atp.atp_state;
            prev_proc = atp.proc_state;
        }

        /* 13. Send CAN status periodically */
        CAN_ATP_Status_t status = {
            .node_id = params.node_address,
            .atp_state = (uint8_t)atp.atp_state,
            .proc_state = (uint8_t)atp.proc_state,
            .signal_aspect = (uint8_t)atp.signal,
            .speed_kmh = (uint16_t)atp.speed_kmh,
            .target_kmh = (uint16_t)atp.target_kmh,
            .odometer_m = atp.odometer_m,
            .faults = (uint8_t)Flash_GetFaultCount()
        };
        CAN_SendStatus(&status);

        /* 14. Kick watchdog */
        IWDG->KR = 0xAAAAU;

        /* 15. Delay */
        uint32_t start = msTicks;
        while ((msTicks - start) < MAIN_LOOP_MS);
    }
}