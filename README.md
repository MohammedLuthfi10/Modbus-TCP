# TinyModbusTCP

A lightweight, robust Modbus TCP Server (Slave) library in C. Designed for embedded systems and Linux/Windows applications.

## Features
- **Protocol Support**: Read Holding Registers (0x03), Write Single Register (0x06), Write Multiple Registers (0x10).
- **Portable**: Decoupled from network layer. Works with BSD Sockets, LwIP, or any buffer-based transport.
- **Safe**: Strict bounds checking to prevent buffer overflows.
- **Endianness**: Handles Big-Endian Modbus protocol on Little-Endian hosts.

## MBAP Header Structure
Modbus TCP uses a 7-byte header called MBAP (Modbus Application Protocol).

```
+---------------------+---------------------+---------------------+---------------------+
|   Transaction ID    |     Protocol ID     |       Length        |       Unit ID       |
|      (2 Bytes)      |      (2 Bytes)      |      (2 Bytes)      |      (1 Byte)       |
+---------------------+---------------------+---------------------+---------------------+
| High Byte | Low Byte| High Byte | Low Byte| High Byte | Low Byte|      Unit ID        |
+---------------------+---------------------+---------------------+---------------------+
```

## Integration Guide

### 1. Define Your Data
Create arrays to hold your register data.
```c
uint16_t MyHoldingRegisters[100]; // Mapped to 40001 - 40100
uint16_t MyInputRegisters[50];    // Mapped to 30001 - 30050
```

### 2. Initialize the Library
Pass the arrays to the library using the `MB_RegisterFile` struct.
```c
#include "modbus_tcp.h"

MB_RegisterFile regFile;
regFile.holdingRegisters = MyHoldingRegisters;
regFile.numHoldingRegisters = 100;
regFile.inputRegisters = MyInputRegisters;
regFile.numInputRegisters = 50;

MB_Init(&regFile);
```

### 3. Process Packets
When a TCP packet arrives, pass the buffer to `MB_ProcessPacket`.
```c
uint8_t rx_buffer[260];
uint8_t tx_buffer[260];
uint16_t tx_len;

// ... receive data into rx_buffer ...

if (MB_ProcessPacket(rx_buffer, rx_len, tx_buffer, &tx_len) == 0) {
    // Send tx_buffer back to client
    send(client_fd, tx_buffer, tx_len, 0);
}
```

## Endianness Note
Modbus is Big-Endian. This library uses internal macros to swap bytes on Little-Endian systems (like x86 and ARM).
- `MB_GET_UINT16`: Reads 2 bytes from buffer and combines them into a 16-bit integer.
- `MB_SET_UINT16`: Splits a 16-bit integer into 2 bytes and writes them to the buffer.

## License
MIT License.
