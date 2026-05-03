/**
 * flash.h – ATP System v3.0 Flash Storage API
 *
 * Uses Sector 11 (0x080E0000, 128 KB) for parameter and log storage.
 */

#ifndef FLASH_H_
#define FLASH_H_

#include <stdint.h>
#include "atp_types.h"

/* ================================================================
 * Flash Layout
 * ================================================================ */
#define FLASH_SECTOR_11_BASE    0x080E0000U
#define FLASH_SECTOR_SIZE       0x00020000U   /* 128 KB */

#define FLASH_PARAMS_OFFSET     0x00000000U   /* Parameters at base */
#define FLASH_FAULT_LOG_OFFSET  0x00001000U   /* Fault log at 4 KB */
#define FLASH_JOURNEY_OFFSET    0x00001800U   /* Journey records at 6 KB */

/* ================================================================
 * Function Prototypes
 * ================================================================ */

/**
 * Initialize flash storage (verify params, load defaults if needed)
 * @return 0 on success, -1 on error
 */
int8_t Flash_Init(void);

/**
 * Read parameters from flash
 * @param params Pointer to parameter structure to fill
 * @return 0 on success, -1 if CRC error (loads defaults)
 */
int8_t Flash_ReadParams(ATP_Params_t *params);

/**
 * Write parameters to flash (erases and rewrites sector)
 * @param params Pointer to parameter structure to write
 * @return 0 on success, -1 on error
 */
int8_t Flash_WriteParams(const ATP_Params_t *params);

/**
 * Append fault entry to log
 * @param entry Fault log entry to append
 * @return 0 on success, -1 if log full
 */
int8_t Flash_LogFault(const Fault_Log_Entry_t *entry);

/**
 * Read fault log entry by index
 * @param index Entry index (0 to FAULT_LOG_MAX_ENTRIES-1)
 * @param entry Pointer to fill with entry data
 * @return 0 on success, -1 if invalid index
 */
int8_t Flash_ReadFault(uint8_t index, Fault_Log_Entry_t *entry);

/**
 * Get count of valid fault log entries
 * @return Number of entries in log
 */
uint8_t Flash_GetFaultCount(void);

/**
 * Clear fault log
 * @return 0 on success, -1 on error
 */
int8_t Flash_ClearFaults(void);

/**
 * Save journey record
 * @param journey Journey record to save
 * @return 0 on success, -1 on error
 */
int8_t Flash_SaveJourney(const Journey_Record_t *journey);

/**
 * Calculate CRC32 for parameter block
 * @param params Parameter structure
 * @return CRC32 value
 */
uint32_t Flash_CalcCRC32(const ATP_Params_t *params);

#endif /* FLASH_H_ */