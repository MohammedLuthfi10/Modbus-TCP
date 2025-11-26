#ifndef MODBUS_TCP_H
#define MODBUS_TCP_H

#include <stdint.h>
#include <stddef.h>

/* ========================================================================== */
/*                                 CONSTANTS                                  */
/* ========================================================================== */

/* Modbus Function Codes */
#define MB_FC_READ_HOLDING_REGS     0x03
#define MB_FC_WRITE_SINGLE_REG      0x06
#define MB_FC_WRITE_MULTIPLE_REGS   0x10

/* Modbus Exception Codes */
#define MB_EX_ILLEGAL_FUNCTION      0x01
#define MB_EX_ILLEGAL_DATA_ADDR     0x02
#define MB_EX_ILLEGAL_DATA_VALUE    0x03
#define MB_EX_SLAVE_DEVICE_FAILURE  0x04

/* MBAP Header Offsets */
#define MB_TCP_TID_HI_IDX           0
#define MB_TCP_TID_LO_IDX           1
#define MB_TCP_PID_HI_IDX           2
#define MB_TCP_PID_LO_IDX           3
#define MB_TCP_LEN_HI_IDX           4
#define MB_TCP_LEN_LO_IDX           5
#define MB_TCP_UID_IDX              6
#define MB_TCP_FUNC_IDX             7

/* Header Length: 7 bytes MBAP + 1 byte Function Code = 8 bytes to start parsing */
#define MB_MBAP_SIZE                7

/* ========================================================================== */
/*                                   TYPES                                    */
/* ========================================================================== */

/**
 * @brief Modbus Register File Structure
 * 
 * Holds pointers to the application's data arrays.
 * The library does not own this memory; it just reads/writes to it.
 */
typedef struct {
    uint16_t *holdingRegisters;     /* Pointer to Holding Register Array (R/W) */
    uint16_t numHoldingRegisters;   /* Size of Holding Register Array */
    
    uint16_t *inputRegisters;       /* Pointer to Input Register Array (Read Only) */
    uint16_t numInputRegisters;     /* Size of Input Register Array */
} MB_RegisterFile;

/* ========================================================================== */
/*                                    API                                     */
/* ========================================================================== */

/**
 * @brief Initialize the Modbus Library
 * 
 * @param regFile Pointer to the register file structure containing data arrays.
 */
void MB_Init(MB_RegisterFile *regFile);

/**
 * @brief Process a received Modbus TCP Packet
 * 
 * Parses the RX buffer, executes the command, and populates the TX buffer.
 * 
 * @param rx_buf Pointer to received data
 * @param rx_len Length of received data
 * @param tx_buf Pointer to buffer where response will be written
 * @param tx_len Pointer to variable where response length will be written
 * @return 0 on success (response generated), -1 on ignore (invalid packet/silent drop)
 */
int MB_ProcessPacket(uint8_t *rx_buf, uint16_t rx_len, uint8_t *tx_buf, uint16_t *tx_len);

#endif /* MODBUS_TCP_H */
