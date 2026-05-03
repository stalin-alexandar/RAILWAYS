/**
 * can.h – ATP System v3.0 CAN Bus Driver
 *
 * CAN1 @ 500 kbps on PB8 (RX) / PB9 (TX)
 */

#ifndef CAN_H_
#define CAN_H_

#include <stdint.h>
#include "atp_types.h"

/* ================================================================
 * CAN Configuration
 * ================================================================ */
#define CAN_BAUDRATE_500K       500000U

/* ================================================================
 * Receive FIFO Size
 * ================================================================ */
#define CAN_RX_FIFO_SIZE        16U

/* ================================================================
 * CAN Message Structure
 * ================================================================ */
typedef struct {
    uint32_t id;                /* Extended 29-bit ID */
    uint8_t  dlc;               /* Data length (0-8) */
    uint8_t  data[8];           /* Data bytes */
} CAN_Message_t;

/* ================================================================
 * Function Prototypes
 * ================================================================ */

/**
 * Initialize CAN1 peripheral
 * @param node_id This node's address (1-8)
 * @return 0 on success, -1 on error
 */
int8_t CAN_Init(uint8_t node_id);

/**
 * Transmit CAN message
 * @param msg Pointer to message structure
 * @return 0 on success, -1 if TX buffer full
 */
int8_t CAN_Transmit(const CAN_Message_t *msg);

/**
 * Check if message available in RX FIFO
 * @return 1 if message available, 0 otherwise
 */
uint8_t CAN_RxAvailable(void);

/**
 * Receive message from RX FIFO
 * @param msg Pointer to message structure to fill
 * @return 0 on success, -1 if FIFO empty
 */
int8_t CAN_Receive(CAN_Message_t *msg);

/**
 * Send ATP status broadcast
 * @param status ATP status structure
 * @return 0 on success, -1 on error
 */
int8_t CAN_SendStatus(const CAN_ATP_Status_t *status);

/**
 * Send speed report
 * @param node_id Node address
 * @param speed_kmh Current speed
 * @param odometer_m Current odometer
 * @return 0 on success, -1 on error
 */
int8_t CAN_SendSpeed(uint8_t node_id, uint16_t speed_kmh, uint32_t odometer_m);

/**
 * Send fault event
 * @param node_id Node address
 * @param fault_type Fault type
 * @param timestamp_ms Event timestamp
 * @return 0 on success, -1 on error
 */
int8_t CAN_SendFault(uint8_t node_id, uint8_t fault_type, uint32_t timestamp_ms);

/**
 * Process received command
 * @param msg Received CAN message
 * @param cmd Output command structure
 * @return 0 if valid ATP command, -1 otherwise
 */
int8_t CAN_ParseCommand(const CAN_Message_t *msg, CAN_ATP_Command_t *cmd);

/**
 * Get CAN error status
 * @return Error flags (bitmask)
 */
uint8_t CAN_GetErrors(void);

/**
 * Check if bus-off state
 * @return 1 if bus-off, 0 if operational
 */
uint8_t CAN_IsBusOff(void);

/**
 * Request bus recovery (leave bus-off state)
 * @return 0 on success
 */
int8_t CAN_RequestRecovery(void);

#endif /* CAN_H_ */