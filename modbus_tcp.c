#include "modbus_tcp.h"
#include <string.h>

/* ========================================================================== */
/*                               PRIVATE GLOBALS                              */
/* ========================================================================== */

static MB_RegisterFile *g_regFile = NULL;

/* ========================================================================== */
/*                               PRIVATE MACROS                               */
/* ========================================================================== */

/* Endianness Helpers - Modbus is Big Endian */
/* We assume the host is Little Endian (x86/ARM default). 
   If Host is Big Endian, these macros should be no-ops. 
   For portability, we implement manual byte swapping. */

#define MB_SWAP_UINT16(x)   ((((x) & 0x00FF) << 8) | (((x) & 0xFF00) >> 8))

/* Read/Write 16-bit word from byte buffer (Big Endian) */
#define MB_GET_UINT16(buf, idx) \
    ((uint16_t)((buf)[(idx)] << 8) | (uint16_t)((buf)[(idx) + 1]))

#define MB_SET_UINT16(buf, idx, val) do { \
    (buf)[(idx)] = (uint8_t)(((val) >> 8) & 0xFF); \
    (buf)[(idx) + 1] = (uint8_t)((val) & 0xFF); \
} while(0)

/* ========================================================================== */
/*                             PRIVATE PROTOTYPES                             */
/* ========================================================================== */

static void MB_BuildException(uint8_t *tx_buf, uint16_t *tx_len, uint8_t func_code, uint8_t exception_code);
static void MB_HandleReadHoldingRegisters(uint8_t *rx_buf, uint8_t *tx_buf, uint16_t *tx_len);
static void MB_HandleWriteSingleRegister(uint8_t *rx_buf, uint8_t *tx_buf, uint16_t *tx_len);
static void MB_HandleWriteMultipleRegisters(uint8_t *rx_buf, uint8_t *tx_buf, uint16_t *tx_len);

/* ========================================================================== */
/*                               PUBLIC FUNCTIONS                             */
/* ========================================================================== */

void MB_Init(MB_RegisterFile *regFile)
{
    g_regFile = regFile;
}

int MB_ProcessPacket(uint8_t *rx_buf, uint16_t rx_len, uint8_t *tx_buf, uint16_t *tx_len)
{
    if (g_regFile == NULL || rx_buf == NULL || tx_buf == NULL || tx_len == NULL) {
        return -1;
    }

    /* 1. Validate Minimum Length (MBAP + Function Code) */
    if (rx_len < MB_MBAP_SIZE + 1) {
        return -1; /* Too short, ignore */
    }

    /* 2. Parse MBAP Header */
    uint16_t tid = MB_GET_UINT16(rx_buf, MB_TCP_TID_HI_IDX);
    uint16_t pid = MB_GET_UINT16(rx_buf, MB_TCP_PID_HI_IDX);
    uint16_t len = MB_GET_UINT16(rx_buf, MB_TCP_LEN_HI_IDX);
    uint8_t  uid = rx_buf[MB_TCP_UID_IDX];
    uint8_t  func_code = rx_buf[MB_TCP_FUNC_IDX];

    /* Protocol ID must be 0 for Modbus TCP */
    if (pid != 0) {
        return -1;
    }

    /* Length check: The length field is the number of following bytes (UID + PDU) */
    /* rx_len must be at least (6 bytes MBAP prefix) + (len value) */
    if (rx_len < (6 + len)) {
        return -1; /* Incomplete packet */
    }

    /* 3. Prepare Response Header (Echo TID, PID, UID) */
    MB_SET_UINT16(tx_buf, MB_TCP_TID_HI_IDX, tid);
    MB_SET_UINT16(tx_buf, MB_TCP_PID_HI_IDX, pid);
    tx_buf[MB_TCP_UID_IDX] = uid;
    
    /* Default response length (MBAP + PDU), will be updated by handlers */
    *tx_len = 0; 

    /* 4. Dispatch based on Function Code */
    switch (func_code) {
        case MB_FC_READ_HOLDING_REGS:
            MB_HandleReadHoldingRegisters(rx_buf, tx_buf, tx_len);
            break;
        
        case MB_FC_WRITE_SINGLE_REG:
            MB_HandleWriteSingleRegister(rx_buf, tx_buf, tx_len);
            break;

        case MB_FC_WRITE_MULTIPLE_REGS:
            MB_HandleWriteMultipleRegisters(rx_buf, tx_buf, tx_len);
            break;

        default:
            MB_BuildException(tx_buf, tx_len, func_code, MB_EX_ILLEGAL_FUNCTION);
            break;
    }

    /* 5. Finalize Length in MBAP Header */
    /* Length = bytes following the Length field (UID + PDU) */
    /* *tx_len currently holds the total size. MBAP prefix is 6 bytes. */
    /* So Length value = *tx_len - 6 */
    if (*tx_len >= 6) {
        uint16_t packet_len = *tx_len - 6;
        MB_SET_UINT16(tx_buf, MB_TCP_LEN_HI_IDX, packet_len);
        return 0; /* Success */
    } else {
        return -1; /* Should not happen if handlers are correct */
    }
}

/* ========================================================================== */
/*                             PRIVATE FUNCTIONS                              */
/* ========================================================================== */

static void MB_BuildException(uint8_t *tx_buf, uint16_t *tx_len, uint8_t func_code, uint8_t exception_code)
{
    /* Exception PDU: Function Code + 0x80, Exception Code */
    tx_buf[MB_TCP_FUNC_IDX] = func_code | 0x80;
    tx_buf[MB_TCP_FUNC_IDX + 1] = exception_code;
    
    /* Total Length: 7 bytes MBAP + 1 byte FC + 1 byte ExCode = 9 bytes */
    *tx_len = 9;
}

static void MB_HandleReadHoldingRegisters(uint8_t *rx_buf, uint8_t *tx_buf, uint16_t *tx_len)
{
    uint16_t start_addr = MB_GET_UINT16(rx_buf, 8);
    uint16_t quantity   = MB_GET_UINT16(rx_buf, 10);

    /* Validate Quantity (1 to 125 registers) */
    if (quantity < 1 || quantity > 125) {
        MB_BuildException(tx_buf, tx_len, MB_FC_READ_HOLDING_REGS, MB_EX_ILLEGAL_DATA_VALUE);
        return;
    }

    /* Validate Address Range */
    /* Note: Modbus PDU addresses are 0-based. 40001 is address 0. */
    if ((start_addr + quantity) > g_regFile->numHoldingRegisters) {
        MB_BuildException(tx_buf, tx_len, MB_FC_READ_HOLDING_REGS, MB_EX_ILLEGAL_DATA_ADDR);
        return;
    }

    /* Build Response */
    tx_buf[MB_TCP_FUNC_IDX] = MB_FC_READ_HOLDING_REGS;
    uint8_t byte_count = quantity * 2;
    tx_buf[MB_TCP_FUNC_IDX + 1] = byte_count;

    /* Copy Data */
    uint16_t *regs = g_regFile->holdingRegisters;
    uint16_t tx_idx = MB_TCP_FUNC_IDX + 2;
    
    for (uint16_t i = 0; i < quantity; i++) {
        uint16_t val = regs[start_addr + i];
        MB_SET_UINT16(tx_buf, tx_idx, val);
        tx_idx += 2;
    }

    *tx_len = tx_idx;
}

static void MB_HandleWriteSingleRegister(uint8_t *rx_buf, uint8_t *tx_buf, uint16_t *tx_len)
{
    uint16_t addr = MB_GET_UINT16(rx_buf, 8);
    uint16_t val  = MB_GET_UINT16(rx_buf, 10);

    /* Validate Address */
    if (addr >= g_regFile->numHoldingRegisters) {
        MB_BuildException(tx_buf, tx_len, MB_FC_WRITE_SINGLE_REG, MB_EX_ILLEGAL_DATA_ADDR);
        return;
    }

    /* Write Data */
    g_regFile->holdingRegisters[addr] = val;

    /* Build Response (Echo Request) */
    tx_buf[MB_TCP_FUNC_IDX] = MB_FC_WRITE_SINGLE_REG;
    MB_SET_UINT16(tx_buf, 8, addr);
    MB_SET_UINT16(tx_buf, 10, val);

    *tx_len = 12; /* MBAP(7) + FC(1) + Addr(2) + Val(2) = 12 */
}

static void MB_HandleWriteMultipleRegisters(uint8_t *rx_buf, uint8_t *tx_buf, uint16_t *tx_len)
{
    uint16_t start_addr = MB_GET_UINT16(rx_buf, 8);
    uint16_t quantity   = MB_GET_UINT16(rx_buf, 10);
    uint8_t  byte_count = rx_buf[12];

    /* Validate Quantity (1 to 123 registers) */
    if (quantity < 1 || quantity > 123) {
        MB_BuildException(tx_buf, tx_len, MB_FC_WRITE_MULTIPLE_REGS, MB_EX_ILLEGAL_DATA_VALUE);
        return;
    }

    /* Validate Byte Count matches Quantity */
    if (byte_count != (quantity * 2)) {
        MB_BuildException(tx_buf, tx_len, MB_FC_WRITE_MULTIPLE_REGS, MB_EX_ILLEGAL_DATA_VALUE);
        return;
    }

    /* Validate Address Range */
    if ((start_addr + quantity) > g_regFile->numHoldingRegisters) {
        MB_BuildException(tx_buf, tx_len, MB_FC_WRITE_MULTIPLE_REGS, MB_EX_ILLEGAL_DATA_ADDR);
        return;
    }

    /* Write Data */
    uint16_t *regs = g_regFile->holdingRegisters;
    uint16_t rx_idx = 13; /* Data starts after Byte Count */

    for (uint16_t i = 0; i < quantity; i++) {
        uint16_t val = MB_GET_UINT16(rx_buf, rx_idx);
        regs[start_addr + i] = val;
        rx_idx += 2;
    }

    /* Build Response */
    tx_buf[MB_TCP_FUNC_IDX] = MB_FC_WRITE_MULTIPLE_REGS;
    MB_SET_UINT16(tx_buf, 8, start_addr);
    MB_SET_UINT16(tx_buf, 10, quantity);

    *tx_len = 12; /* MBAP(7) + FC(1) + Addr(2) + Quant(2) = 12 */
}
