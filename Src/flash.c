/**
 * flash.c – ATP System v3.0 Flash Storage Implementation
 */

#include "flash.h"
#include "stm32f407xx.h"

/* ================================================================
 * Private Variables
 * ================================================================ */
static ATP_Params_t cached_params;
static uint8_t params_loaded = 0;
static uint8_t fault_count = 0;

/* ================================================================
 * CRC32 Lookup Table
 * ================================================================ */
static const uint32_t crc32_table[16] = {
    0x00000000U, 0x1DB71064U, 0x3B6E20C8U, 0x26D930ACU,
    0x76DC4190U, 0x6B6B51F4U, 0x4DB26158U, 0x5005713CU,
    0xEDB88320U, 0xF00F9344U, 0xD6D6A3E8U, 0xCB61B38CU,
    0x9B64C2B0U, 0x86D3D2D4U, 0xA00AE278U, 0xBDBDF21CU
};

/* ================================================================
 * CRC32 Calculation
 * ================================================================ */
uint32_t Flash_CalcCRC32(const ATP_Params_t *params)
{
    const uint8_t *data = (const uint8_t *)params;
    uint32_t crc = 0xFFFFFFFFU;
    uint32_t len = sizeof(ATP_Params_t) - sizeof(uint32_t); /* Exclude CRC field */

    for (uint32_t i = 0; i < len; i++) {
        crc = crc32_table[(crc ^ data[i]) & 0x0FU] ^ (crc >> 4);
        crc = crc32_table[(crc ^ (data[i] >> 4)) & 0x0FU] ^ (crc >> 4);
    }

    return ~crc;
}

/* ================================================================
 * Flash Unlock
 * ================================================================ */
static void Flash_Unlock(void)
{
    FLASH->KEYR = 0x45670123U;
    FLASH->KEYR = 0xCDEF89ABU;
}

/* ================================================================
 * Flash Lock
 * ================================================================ */
static void Flash_Lock(void)
{
    FLASH->CR |= FLASH_CR_LOCK;
}

/* ================================================================
 * Wait for Flash Operation Complete
 * ================================================================ */
static int8_t Flash_WaitBusy(void)
{
    uint32_t timeout = 100000U;
    while ((FLASH->SR & FLASH_SR_BSY) && timeout--);
    if (timeout == 0) return -1;

    if (FLASH->SR & FLASH_SR_EOP) {
        FLASH->SR = FLASH_SR_EOP;
    }
    return 0;
}

/* ================================================================
 * Erase Sector 11
 * ================================================================ */
static int8_t Flash_EraseSector11(void)
{
    Flash_Unlock();

    /* Select sector 11 */
    FLASH->CR &= ~FLASH_CR_SNB;
    FLASH->CR |= (11U << 3) | FLASH_CR_SER;

    /* Start erase */
    FLASH->CR |= FLASH_CR_STRT;

    /* Wait for completion */
    int8_t result = Flash_WaitBusy();

    /* Clear SER bit */
    FLASH->CR &= ~FLASH_CR_SER;

    Flash_Lock();
    return result;
}

/* ================================================================
 * Program Word to Flash
 * ================================================================ */
static int8_t Flash_ProgramWord(uint32_t address, uint32_t data)
{
    Flash_Unlock();

    FLASH->CR |= FLASH_CR_PG;

    *(volatile uint32_t *)address = data;

    int8_t result = Flash_WaitBusy();

    FLASH->CR &= ~FLASH_CR_PG;

    Flash_Lock();
    return result;
}

/* ================================================================
 * Initialize Flash Storage
 * ================================================================ */
int8_t Flash_Init(void)
{
    /* Try to read existing parameters */
    ATP_Params_t temp_params;
    volatile uint32_t *flash_ptr = (volatile uint32_t *)FLASH_SECTOR_11_BASE;

    /* Copy from flash */
    uint32_t *dst = (uint32_t *)&temp_params;
    for (uint8_t i = 0; i < sizeof(ATP_Params_t) / 4; i++) {
        dst[i] = flash_ptr[i];
    }

    /* Verify magic and CRC */
    if (temp_params.magic == ATP_PARAMS_MAGIC) {
        uint32_t calc_crc = Flash_CalcCRC32(&temp_params);
        if (calc_crc == temp_params.crc) {
            cached_params = temp_params;
            params_loaded = 1;
        }
    }

    /* If no valid params, initialize defaults */
    if (!params_loaded) {
        cached_params = (ATP_Params_t)ATP_PARAMS_DEFAULTS;
        cached_params.crc = Flash_CalcCRC32(&cached_params);
        Flash_WriteParams(&cached_params);
        params_loaded = 1;
    }

    /* Count fault log entries */
    fault_count = 0;
    volatile Fault_Log_Entry_t *fault_base = (volatile Fault_Log_Entry_t *)
        (FLASH_SECTOR_11_BASE + FLASH_FAULT_LOG_OFFSET);

    for (uint8_t i = 0; i < FAULT_LOG_MAX_ENTRIES; i++) {
        if (fault_base[i].timestamp_ms != 0xFFFFFFFFU &&
            fault_base[i].timestamp_ms != 0) {
            fault_count++;
        }
    }

    return 0;
}

/* ================================================================
 * Read Parameters
 * ================================================================ */
int8_t Flash_ReadParams(ATP_Params_t *params)
{
    if (params_loaded) {
        *params = cached_params;
        return 0;
    }

    /* Load from flash */
    volatile uint32_t *flash_ptr = (volatile uint32_t *)FLASH_SECTOR_11_BASE;
    uint32_t *dst = (uint32_t *)params;
    for (uint8_t i = 0; i < sizeof(ATP_Params_t) / 4; i++) {
        dst[i] = flash_ptr[i];
    }

    /* Verify CRC */
    if (params->magic != ATP_PARAMS_MAGIC) {
        /* Return defaults */
        *params = (ATP_Params_t)ATP_PARAMS_DEFAULTS;
        return -1;
    }

    uint32_t calc_crc = Flash_CalcCRC32(params);
    if (calc_crc != params->crc) {
        *params = (ATP_Params_t)ATP_PARAMS_DEFAULTS;
        return -1;
    }

    return 0;
}

/* ================================================================
 * Write Parameters
 * ================================================================ */
int8_t Flash_WriteParams(const ATP_Params_t *params)
{
    /* Read current fault log to preserve */
    Fault_Log_Entry_t fault_backup[FAULT_LOG_MAX_ENTRIES];
    volatile Fault_Log_Entry_t *fault_base = (volatile Fault_Log_Entry_t *)
        (FLASH_SECTOR_11_BASE + FLASH_FAULT_LOG_OFFSET);

    for (uint8_t i = 0; i < FAULT_LOG_MAX_ENTRIES; i++) {
        fault_backup[i] = fault_base[i];
    }

    /* Erase sector */
    if (Flash_EraseSector11() != 0) {
        return -1;
    }

    /* Write parameters */
    const uint32_t *src = (const uint32_t *)params;
    uint32_t addr = FLASH_SECTOR_11_BASE;

    for (uint8_t i = 0; i < sizeof(ATP_Params_t) / 4; i++) {
        if (Flash_ProgramWord(addr, src[i]) != 0) {
            return -1;
        }
        addr += 4;
    }

    /* Restore fault log */
    addr = FLASH_SECTOR_11_BASE + FLASH_FAULT_LOG_OFFSET;
    for (uint8_t i = 0; i < FAULT_LOG_MAX_ENTRIES; i++) {
        if (fault_backup[i].timestamp_ms != 0 &&
            fault_backup[i].timestamp_ms != 0xFFFFFFFFU) {
            const uint32_t *fsrc = (const uint32_t *)&fault_backup[i];
            for (uint8_t j = 0; j < sizeof(Fault_Log_Entry_t) / 4; j++) {
                Flash_ProgramWord(addr, fsrc[j]);
                addr += 4;
            }
        } else {
            addr += sizeof(Fault_Log_Entry_t);
        }
    }

    cached_params = *params;
    return 0;
}

/* ================================================================
 * Log Fault
 * ================================================================ */
int8_t Flash_LogFault(const Fault_Log_Entry_t *entry)
{
    /* Find next empty slot (linear search, avoid erase cycle) */
    volatile Fault_Log_Entry_t *fault_base = (volatile Fault_Log_Entry_t *)
        (FLASH_SECTOR_11_BASE + FLASH_FAULT_LOG_OFFSET);

    uint8_t slot = 0;
    for (uint8_t i = 0; i < FAULT_LOG_MAX_ENTRIES; i++) {
        if (fault_base[i].timestamp_ms == 0xFFFFFFFFU ||
            fault_base[i].timestamp_ms == 0) {
            slot = i;
            break;
        }
        slot = i; /* Will overwrite last if full */
    }

    /* If log is full, we need to erase and start over */
    if (slot == FAULT_LOG_MAX_ENTRIES - 1 &&
        fault_base[slot].timestamp_ms != 0xFFFFFFFFU &&
        fault_base[slot].timestamp_ms != 0) {
        /* Log full - clear it */
        Flash_ClearFaults();
        slot = 0;
    }

    /* Program entry */
    uint32_t addr = FLASH_SECTOR_11_BASE + FLASH_FAULT_LOG_OFFSET +
                    (slot * sizeof(Fault_Log_Entry_t));
    const uint32_t *src = (const uint32_t *)entry;

    Flash_Unlock();
    FLASH->CR |= FLASH_CR_PG;

    for (uint8_t i = 0; i < sizeof(Fault_Log_Entry_t) / 4; i++) {
        *(volatile uint32_t *)addr = src[i];
        addr += 4;
        Flash_WaitBusy();
    }

    FLASH->CR &= ~FLASH_CR_PG;
    Flash_Lock();

    fault_count++;
    return 0;
}

/* ================================================================
 * Read Fault Entry
 * ================================================================ */
int8_t Flash_ReadFault(uint8_t index, Fault_Log_Entry_t *entry)
{
    if (index >= FAULT_LOG_MAX_ENTRIES) {
        return -1;
    }

    volatile Fault_Log_Entry_t *fault_base = (volatile Fault_Log_Entry_t *)
        (FLASH_SECTOR_11_BASE + FLASH_FAULT_LOG_OFFSET);

    *entry = fault_base[index];
    return 0;
}

/* ================================================================
 * Get Fault Count
 * ================================================================ */
uint8_t Flash_GetFaultCount(void)
{
    return fault_count;
}

/* ================================================================
 * Clear Fault Log
 * ================================================================ */
int8_t Flash_ClearFaults(void)
{
    /* We need to preserve parameters, so read them first */
    ATP_Params_t params;
    Flash_ReadParams(&params);

    /* Erase entire sector */
    if (Flash_EraseSector11() != 0) {
        return -1;
    }

    /* Rewrite parameters */
    params.crc = Flash_CalcCRC32(&params);
    Flash_WriteParams(&params);

    fault_count = 0;
    return 0;
}

/* ================================================================
 * Save Journey Record
 * ================================================================ */
int8_t Flash_SaveJourney(const Journey_Record_t *journey)
{
    uint32_t addr = FLASH_SECTOR_11_BASE + FLASH_JOURNEY_OFFSET;
    const uint32_t *src = (const uint32_t *)journey;

    /* Program journey record */
    for (uint8_t i = 0; i < sizeof(Journey_Record_t) / 4; i++) {
        if (Flash_ProgramWord(addr, src[i]) != 0) {
            return -1;
        }
        addr += 4;
    }

    return 0;
}