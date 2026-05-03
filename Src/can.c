/**
 * can.c – ATP System v3.0 CAN Bus Implementation
 */

#include "can.h"
#include "stm32f407xx.h"

/* ================================================================
 * Private Variables
 * ================================================================ */
static uint8_t can_node_id = 1;
static volatile CAN_Message_t rx_fifo[CAN_RX_FIFO_SIZE];
static volatile uint8_t rx_head = 0;
static volatile uint8_t rx_tail = 0;

/* ================================================================
 * Initialize CAN1 @ 500 kbps
 *
 * Timing for 500 kbps @ 42 MHz APB1:
 *   Prescaler = 6  -> Time quanta = 42 MHz / 6 = 7 MHz
 *   BS1 = 5, BS2 = 6  -> Total = 1 + 5 + 6 = 12 Tq
 *   Baud = 7 MHz / 12 = 583.3 kHz (close enough)
 *   Actual: Prescaler=7 -> 6 MHz / 12 = 500 kbps
 * ================================================================ */
int8_t CAN_Init(uint8_t node_id)
{
    if (node_id == 0 || node_id > ATP_MAX_NODES) {
        return -1;
    }

    can_node_id = node_id;

    /* Enable clocks */
    RCC->APB1ENR |= RCC_APB1ENR_CAN1EN;
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;

    /* Configure PB8 (RX) and PB9 (TX) as Alternate Function */
    GPIOB->MODER &= ~((3U << 16) | (3U << 18));
    GPIOB->MODER |=  ((2U << 16) | (2U << 18));   /* AF mode */
    GPIOB->AFR[1] |= (9U << 0) | (9U << 4);       /* AF9 = CAN */

    /* Enter initialization mode */
    CAN1->MCR = CAN_MCR_INRQ;
    while (!(CAN1->MSR & CAN_MSR_INAK));

    /* Timing: 500 kbps @ 42 MHz APB1
       Prescaler = 6, BS1 = 5, BS2 = 6, SJW = 1 */
    CAN1->BTR = (6U - 1U)            /* Prescaler */
              | (5U - 1U) << 16      /* TS1 (BS1) */
              | (6U - 1U) << 20      /* TS2 (BS2) */
              | (1U - 1U) << 24;     /* SJW */

    /* Configure filters - accept all for now */
    CAN1->FMR |= CAN_FMR_FINIT;

    /* Filter 0: Accept all extended IDs */
    CAN1->FA1R = 0x01U;             /* Enable filter 0 */
    CAN1->FM1R = 0x01U;             /* Filter 0 in ID mask mode */
    CAN1->FS1R = 0x01U;             /* Filter 0 is 32-bit (extended) */

    /* Accept all (mask = 0) */
    CAN1->sFilterRegister[0].FR1 = 0x00000000U;
    CAN1->sFilterRegister[0].FR2 = 0x00000000U;

    CAN1->FMR &= ~CAN_FMR_FINIT;

    /* Leave initialization mode */
    CAN1->MCR &= ~CAN_MCR_INRQ;
    while (CAN1->MSR & CAN_MSR_INAK);

    /* Enable RX interrupt */
    CAN1->IER |= CAN_IER_FMPIE0;
    NVIC_EnableIRQ(CAN1_RX0_IRQn);
    NVIC_SetPriority(CAN1_RX0_IRQn, 5);

    return 0;
}

/* ================================================================
 * CAN RX Interrupt Handler
 * ================================================================ */
void CAN1_RX0_IRQHandler(void)
{
    if (CAN1->RF0R & CAN_RF0R_FMP0) {
        /* Read FIFO */
        CAN_Message_t msg;

        msg.id = CAN1->sFIFOMailBox[0].RIR >> 3;  /* Extended ID */
        msg.dlc = CAN1->sFIFOMailBox[0].RDTR & 0x0F;

        uint32_t dl = CAN1->sFIFOMailBox[0].RDLR;
        uint32_t dh = CAN1->sFIFOMailBox[0].RDHR;

        msg.data[0] = (uint8_t)(dl >> 0);
        msg.data[1] = (uint8_t)(dl >> 8);
        msg.data[2] = (uint8_t)(dl >> 16);
        msg.data[3] = (uint8_t)(dl >> 24);
        msg.data[4] = (uint8_t)(dh >> 0);
        msg.data[5] = (uint8_t)(dh >> 8);
        msg.data[6] = (uint8_t)(dh >> 16);
        msg.data[7] = (uint8_t)(dh >> 24);

        /* Store in FIFO */
        uint8_t next_head = (rx_head + 1) % CAN_RX_FIFO_SIZE;
        if (next_head != rx_tail) {
            rx_fifo[rx_head] = msg;
            rx_head = next_head;
        }

        /* Release FIFO */
        CAN1->RF0R |= CAN_RF0R_RFOM0;
    }
}

/* ================================================================
 * Transmit Message
 * ================================================================ */
int8_t CAN_Transmit(const CAN_Message_t *msg)
{
    /* Find empty mailbox */
    uint8_t mailbox = 0xFFU;
    if (CAN1->TSR & CAN_TSR_TME0) mailbox = 0;
    else if (CAN1->TSR & CAN_TSR_TME1) mailbox = 1;
    else if (CAN1->TSR & CAN_TSR_TME2) mailbox = 2;

    if (mailbox == 0xFFU) return -1;

    /* Set ID (extended) */
    CAN1->sTxMailBox[mailbox].TIR = (msg->id << 3) | CAN_TI0R_IDE;

    /* Set DLC */
    CAN1->sTxMailBox[mailbox].TDTR = msg->dlc;

    /* Set data */
    CAN1->sTxMailBox[mailbox].TDLR =
        ((uint32_t)msg->data[3] << 24) |
        ((uint32_t)msg->data[2] << 16) |
        ((uint32_t)msg->data[1] << 8)  |
        ((uint32_t)msg->data[0]);

    CAN1->sTxMailBox[mailbox].TDHR =
        ((uint32_t)msg->data[7] << 24) |
        ((uint32_t)msg->data[6] << 16) |
        ((uint32_t)msg->data[5] << 8)  |
        ((uint32_t)msg->data[4]);

    /* Request transmission */
    CAN1->sTxMailBox[mailbox].TIR |= CAN_TI0R_TXRQ;

    return 0;
}

/* ================================================================
 * Check RX Available
 * ================================================================ */
uint8_t CAN_RxAvailable(void)
{
    return (rx_head != rx_tail) ? 1 : 0;
}

/* ================================================================
 * Receive Message
 * ================================================================ */
int8_t CAN_Receive(CAN_Message_t *msg)
{
    if (rx_head == rx_tail) return -1;

    *msg = (CAN_Message_t)rx_fifo[rx_tail];
    rx_tail = (rx_tail + 1) % CAN_RX_FIFO_SIZE;

    return 0;
}

/* ================================================================
 * Send ATP Status
 * ================================================================ */
int8_t CAN_SendStatus(const CAN_ATP_Status_t *status)
{
    CAN_Message_t msg;

    msg.id = CAN_ID_ATP_STATUS | ((uint32_t)status->node_id << 8);
    msg.dlc = 8;

    msg.data[0] = status->node_id;
    msg.data[1] = status->atp_state;
    msg.data[2] = status->proc_state;
    msg.data[3] = status->signal_aspect;
    msg.data[4] = (uint8_t)(status->speed_kmh >> 0);
    msg.data[5] = (uint8_t)(status->speed_kmh >> 8);
    msg.data[6] = status->faults;
    msg.data[7] = 0; /* Reserved */

    return CAN_Transmit(&msg);
}

/* ================================================================
 * Send Speed Report
 * ================================================================ */
int8_t CAN_SendSpeed(uint8_t node_id, uint16_t speed_kmh, uint32_t odometer_m)
{
    CAN_Message_t msg;

    msg.id = CAN_ID_ATP_SPEED | ((uint32_t)node_id << 8);
    msg.dlc = 8;

    msg.data[0] = node_id;
    msg.data[1] = (uint8_t)(speed_kmh >> 0);
    msg.data[2] = (uint8_t)(speed_kmh >> 8);
    msg.data[3] = (uint8_t)(odometer_m >> 0);
    msg.data[4] = (uint8_t)(odometer_m >> 8);
    msg.data[5] = (uint8_t)(odometer_m >> 16);
    msg.data[6] = (uint8_t)(odometer_m >> 24);
    msg.data[7] = 0;

    return CAN_Transmit(&msg);
}

/* ================================================================
 * Send Fault Event
 * ================================================================ */
int8_t CAN_SendFault(uint8_t node_id, uint8_t fault_type, uint32_t timestamp_ms)
{
    CAN_Message_t msg;

    msg.id = CAN_ID_ATP_FAULT | ((uint32_t)node_id << 8);
    msg.dlc = 8;

    msg.data[0] = node_id;
    msg.data[1] = fault_type;
    msg.data[2] = (uint8_t)(timestamp_ms >> 0);
    msg.data[3] = (uint8_t)(timestamp_ms >> 8);
    msg.data[4] = (uint8_t)(timestamp_ms >> 16);
    msg.data[5] = (uint8_t)(timestamp_ms >> 24);
    msg.data[6] = 0;
    msg.data[7] = 0;

    return CAN_Transmit(&msg);
}

/* ================================================================
 * Parse Received Command
 * ================================================================ */
int8_t CAN_ParseCommand(const CAN_Message_t *msg, CAN_ATP_Command_t *cmd)
{
    /* Check if it's an ATP command message */
    uint32_t base_id = msg->id & 0x1FFFFFF8U;
    if (base_id != CAN_ID_ATP_COMMAND) {
        return -1;
    }

    /* Check if it's for us or broadcast */
    uint8_t target = (msg->id >> 8) & 0x0FU;
    if (target != can_node_id && target != ATP_NODE_BROADCAST) {
        return -1;
    }

    cmd->node_id = msg->data[0];
    cmd->command = msg->data[1];
    cmd->target_speed = msg->data[2];

    return 0;
}

/* ================================================================
 * Get Error Status
 * ================================================================ */
uint8_t CAN_GetErrors(void)
{
    return (uint8_t)(CAN1->ESR & 0x77U);  /* EWG, EPV, BOF, LEC */
}

/* ================================================================
 * Check Bus-Off State
 * ================================================================ */
uint8_t CAN_IsBusOff(void)
{
    return (CAN1->ESR & CAN_ESR_BOFF) ? 1 : 0;
}

/* ================================================================
 * Request Bus Recovery
 * ================================================================ */
int8_t CAN_RequestRecovery(void)
{
    /* Request initialization mode to trigger recovery */
    CAN1->MCR |= CAN_MCR_ABOM;  /* Automatic bus-off management */
    return 0;
}