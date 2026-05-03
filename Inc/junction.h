/**
 * junction.h – Junction Indicator for Railway ATP System
 *
 * Provides junction detection and indication functionality.
 */
#ifndef JUNCTION_H_
#define JUNCTION_H_

#include <stdint.h>

/* Junction indicator states */
typedef enum {
    JUNCTION_NONE = 0,       /* No junction nearby */
    JUNCTION_APPROACHING,   /* Approaching a junction within 1000m */
    JUNCTION_DIVERGING,     /* Taking the diverging route */
    JUNCTION_STRAIGHT       /* Taking the straight route */
} Junction_State_t;

/* Function prototypes */
void Junction_Init(void);
uint8_t Junction_IsApproaching(uint32_t current_position_m);
void Junction_SetRoute(uint8_t route_type); /* 0=straight, 1=diverging */
void Junction_UpdateIndicators(void);
uint8_t Junction_GetState(void);

#endif /* JUNCTION_H_ */