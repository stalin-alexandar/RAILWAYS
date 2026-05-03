/**
 * junction.c – Junction Indicator Implementation
 */
#include "junction.h"
#include "stm32f407xx.h"

/* Private variables */
static uint8_t current_junction_state = JUNCTION_NONE;
static uint32_t junction_position = 0;

/* Function to initialize junction system */
void Junction_Init(void)
{
    current_junction_state = JUNCTION_NONE;
    junction_position = 0;
}

/* Check if approaching a junction */
uint8_t Junction_IsApproaching(uint32_t current_position_m)
{
    /* Simple implementation: check if within 1000m of known junction position */
    /* In a real system, this would check against a junction database */
    if (junction_position > 0 &&
        current_position_m >= junction_position - 1000 &&
        current_position_m <= junction_position + 1000) {
        current_junction_state = JUNCTION_APPROACHING;
        return 1;
    }
    return 0;
}

/* Set the route type for the junction */
void Junction_SetRoute(uint8_t route_type)
{
    if (route_type == 1) {
        current_junction_state = JUNCTION_DIVERGING;
    } else {
        current_junction_state = JUNCTION_STRAIGHT;
    }
}

/* Update junction indicators (LEDs) */
void Junction_UpdateIndicators(void)
{
    /* Update LEDs based on junction state */
    /* This would control additional LEDs for junction indication */
    /* For now, this is a placeholder for LED control */
}

/* Get current junction state */
uint8_t Junction_GetState(void)
{
    return current_junction_state;
}