/**
 * atp_types.h – ATP System v3.0 Extended Types and Data Structures
 */

#ifndef ATP_TYPES_H_
#define ATP_TYPES_H_

#include <stdint.h>
#include "atp.h"

/* ================================================================
 * Train Node Configuration (CAN addressing)
 * ================================================================ */
#define ATP_MAX_NODES           8U
#define ATP_NODE_BROADCAST      0xFFU

/* ================================================================
 * CAN Message IDs (29-bit extended)
 * ================================================================ */
#define CAN_ID_ATP_STATUS       0x18FFA001U   /* Status broadcast */
#define CAN_ID_ATP_SPEED        0x18FFA002U   /* Speed report */
#define CAN_ID_ATP_COMMAND      0x18FFA003U   /* Command from wayside */
#define CAN_ID_ATP_FAULT        0x18FFA004U   /* Fault event */
#define CAN_ID_WAYSIDE_SIGNAL   0x18FFB001U   /* Signal aspect from wayside */

/* ================================================================
 * Signal Aspects
 * ================================================================ */
typedef enum {
    SIGNAL_CLEAR = 0,       /* Green - proceed at normal speed */
    SIGNAL_CAUTION,         /* Yellow - reduce speed */
    SIGNAL_STOP,            /* Red - stop before signal */
    SIGNAL_DANGER           /* Red + danger - emergency brake */
} Signal_Aspect_t;

/* ================================================================
 * Procedural Control States (ATO)
 * ================================================================ */
typedef enum {
    PROC_IDLE = 0,          /* Stopped, no movement */
    PROC_ACCEL,             /* Accelerating to target */
    PROC_CRUISE,            /* Maintaining target speed */
    PROC_COAST,             /* Coasting within tolerance */
    PROC_BRAKE,             /* Braking to lower speed */
    PROC_STOPPING,          /* Approaching station stop */
    PROC_ESTOP              /* Emergency stop active */
} ATP_Procedural_t;

/* ================================================================
 * Fault Types for Logging
 * ================================================================ */
typedef enum {
    FAULT_NONE = 0,
    FAULT_OVERSPEED,        /* Exceeded emergency threshold */
    FAULT_VIGILANCE_FAIL,   /* Driver vigilance timeout */
    FAULT_RED_SIGNAL,       /* Passed red signal */
    FAULT_ESTOP_BUTTON,     /* E-stop button pressed */
    FAULT_CAN_BUSOFF,       /* CAN bus off error */
    FAULT_FLASH_ERROR,      /* Flash write/erase error */
    FAULT_WATCHDOG_RESET,   /* IWDG triggered reset */
    FAULT_SENSOR_FAIL       /* Speed sensor failure */
} ATP_Fault_t;

/* ================================================================
 * Parameters stored in Flash
 * ================================================================ */
typedef struct {
    uint32_t magic;                 /* Magic number for validation */
    uint16_t speed_warning;         /* km/h */
    uint16_t speed_service;         /* km/h */
    uint16_t speed_emergency;       /* km/h */
    uint16_t speed_max;             /* km/h */
    uint16_t vigilance_timeout_ms;  /* Driver vigilance timeout */
    uint16_t accel_rate;            /* Acceleration limit (km/h per 100ms) */
    uint16_t decel_rate;            /* Deceleration limit (km/h per 100ms) */
    uint16_t jerk_limit;            /* Jerk limit (km/h per 100ms^2) */
    uint16_t coast_tolerance;       /* Speed tolerance for coasting */
    uint8_t  node_address;          /* CAN node address (1-8) */
    uint8_t  reserved[5];           /* Padding */
    uint32_t crc;                   /* CRC32 of above fields */
} ATP_Params_t;

#define ATP_PARAMS_MAGIC        0x41545033U   /* "ATP3" */
#define ATP_PARAMS_DEFAULTS { \
    .magic = ATP_PARAMS_MAGIC, \
    .speed_warning = 110U, \
    .speed_service = 130U, \
    .speed_emergency = 140U, \
    .speed_max = 200U, \
    .vigilance_timeout_ms = 30000U, \
    .accel_rate = 5U, \
    .decel_rate = 8U, \
    .jerk_limit = 2U, \
    .coast_tolerance = 5U, \
    .node_address = 1U, \
    .reserved = {0}, \
    .crc = 0U \
}

/* ================================================================
 * Fault Log Entry
 * ================================================================ */
typedef struct {
    uint32_t timestamp_ms;          /* System tick at fault */
    uint32_t odometer_m;            /* Distance in metres */
    uint16_t speed_kmh;             /* Speed at fault */
    uint8_t  fault_type;           /* ATP_Fault_t */
    uint8_t  atp_state;             /* ATP state at fault */
} Fault_Log_Entry_t;

#define FAULT_LOG_MAX_ENTRIES   64U

/* ================================================================
 * Journey Record
 * ================================================================ */
typedef struct {
    uint32_t start_time;            /* Journey start timestamp */
    uint32_t end_time;             /* Journey end timestamp */
    uint32_t max_speed;            /* Maximum speed reached */
    uint32_t distance_m;           /* Total distance */
    uint16_t fault_count;          /* Number of faults */
    uint8_t  start_node;           /* Starting node address */
    uint8_t  end_node;             /* Ending node address */
} Journey_Record_t;

/* ================================================================
 * CAN Message Structures
 * ================================================================ */
typedef struct {
    uint8_t  node_id;
    uint8_t  atp_state;
    uint8_t  proc_state;
    uint8_t  signal_aspect;
    uint16_t speed_kmh;
    uint16_t target_kmh;
    uint32_t odometer_m;
    uint8_t  faults;
    uint8_t  reserved[3];
} CAN_ATP_Status_t;

typedef struct {
    uint8_t  node_id;
    uint8_t  command;              /* 'R', 'A', 'S', etc. */
    uint8_t  target_speed;         /* 0-200 km/h (for ATO commands) */
    uint8_t  reserved[5];
} CAN_ATP_Command_t;

/* ================================================================
 * Station Database Entry
 * ================================================================ */
typedef struct {
    uint32_t position_m;           /* Odometer position */
    uint32_t platform_length_m;    /* Platform length */
    uint16_t stop_speed_kmh;       /* Speed to enter platform */
    uint8_t  station_id;           /* Station identifier */
    uint8_t  reserved;
} Station_Entry_t;

#define STATION_DB_MAX  16U

/* ================================================================
 * Global State Structure
 * ================================================================ */
typedef struct {
    /* Speed and movement */
    uint32_t speed_kmh;            /* Current speed */
    uint32_t target_kmh;          /* Target speed (ATO) */
    uint32_t odometer_m;          /* Distance travelled */
    Speed_Trend_t trend;          /* Speed trend */

    /* States */
    ATP_State_t atp_state;        /* Safety state */
    ATP_Procedural_t proc_state;  /* Procedural state */

    /* Inputs */
    Signal_Aspect_t signal;       /* Current signal aspect */
    uint8_t vigilance_ok;         /* Vigilance button state */
    uint8_t estop_active;         /* E-stop button state */

    /* Faults */
    uint8_t fault_active;        /* Any fault active */
    ATP_Fault_t last_fault;       /* Most recent fault */

    /* Timing */
    uint32_t last_vigilance_ms;   /* Last vigilance press */
    uint32_t last_update_ms;      /* Last loop update */

    /* Journey */
    uint32_t journey_start_ms;    /* Journey start time */
    uint32_t journey_max_speed;   /* Max speed in journey */
    uint16_t journey_faults;      /* Fault count in journey */
} ATP_Global_t;

#endif /* ATP_TYPES_H_ */