/**
 * atp.h – ATP System v3.0 Constants and Types
 */

#ifndef ATP_H_
#define ATP_H_

#include <stdint.h>

/* ================================================================
 * Speed thresholds (km/h) - Defaults, can be changed via Flash
 * ================================================================ */
#define SPEED_WARNING_DEFAULT      110U
#define SPEED_PERMITTED_DEFAULT    120U
#define SPEED_SERVICE_DEFAULT      130U
#define SPEED_EMERGENCY_DEFAULT    140U
#define SPEED_MAX_KMH              200U

/* ================================================================
 * ADC Configuration
 * ================================================================ */
#define ADC_FILTER_SIZE            8U
#define ADC_DMA_BUFFER_SIZE        8U     /* Double-buffer size */

/* ================================================================
 * Timing Configuration
 * ================================================================ */
#define MAIN_LOOP_MS               100U
#define BRAKE_RAMP_STEP            5U     /* % change per 100 ms */

/* ================================================================
 * UART DMA Configuration
 * ================================================================ */
#define UART_TX_BUFFER_SIZE        256U   /* Circular buffer for TX */

/* ================================================================
 * Input Capture (Wheel Speed)
 * ================================================================ */
#define WHEEL_PULSES_PER_KM        2000U  /* Pulses per km */
#define TIM_IC_CLK_HZ              84000000U  /* 84 MHz */

/* ================================================================
 * ATP Safety States
 * ================================================================ */
typedef enum {
    ATP_NORMAL = 0,
    ATP_WARNING,
    ATP_SERVICE_BRAKE,
    ATP_STOP,
    ATP_EMERGENCY_BRAKE
} ATP_State_t;

/* ================================================================
 * Speed Trend
 * ================================================================ */
typedef enum {
    TREND_STEADY = 0,
    TREND_ACCEL,
    TREND_DECEL
} Speed_Trend_t;

/* ================================================================
 * Brake Control Modes
 * ================================================================ */
typedef enum {
    BRAKE_RELEASE = 0,
    BRAKE_SERVICE,
    BRAKE_EMERGENCY
} Brake_Mode_t;

#endif /* ATP_H_ */