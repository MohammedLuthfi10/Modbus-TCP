# Developer Guide: Debugging & Expanding TinyModbusTCP

Welcome! This guide is designed to help you understand, debug, and expand the `TinyModbusTCP` library. We assume you are new to TCP and Modbus, so we'll break things down simply.

## 1. Understanding the Protocol (The "Why")

### TCP vs. Modbus
- **TCP (Transmission Control Protocol)**: The "Truck". It guarantees your data gets from A to B without errors. It doesn't care *what* the data is.
- **Modbus**: The "Cargo". It's the language the devices speak once the truck arrives.

### The Modbus Packet Structure
Every Modbus TCP message has a 7-byte header called **MBAP** (Modbus Application Protocol).

| Byte Index | Name | Value | Meaning |
| :--- | :--- | :--- | :--- |
| 0, 1 | **Transaction ID** | `0x00, 0x01` | "Message #1". The server must copy this into the response so the client knows which question is being answered. |
| 2, 3 | **Protocol ID** | `0x00, 0x00` | Always 0 for Modbus TCP. |
| 4, 5 | **Length** | `0x00, 0x06` | Number of bytes *remaining* in this packet (Unit ID + Data). |
| 6 | **Unit ID** | `0x01` | Address of the device (useful if behind a gateway, otherwise usually 1). |
| 7 | **Function Code** | `0x03` | "Read Holding Registers". |
| 8... | **Data** | ... | The parameters (e.g., "Start at address 0, give me 10 registers"). |

### Big Endian vs. Little Endian
- **Humans/Modbus (Big Endian)**: We write "1000" as `1000`. In hex, `1000` is `0x03E8`. Stored as `[0x03, 0xE8]`.
- **Computers (Little Endian)**: Intel/ARM processors store `0x03E8` backwards: `[0xE8, 0x03]`.
- **The Code**: You will see macros like `MB_SWAP_UINT16` or `MB_GET_UINT16`. These flip the bytes so your computer understands the network data.

---

## 2. Debugging the Code

### "I sent a packet but got no response!"
1.  **Check the Length**: Modbus TCP is strict. If you say "Length is 6" but send 5 bytes, the code waits for the last byte.
2.  **Check the Protocol ID**: Must be 0.
3.  **Check the Logs**: The `main.c` prints "Received X bytes".
    - If X is 0, the client disconnected.
    - If X > 0 but "Packet ignored", `MB_ProcessPacket` returned -1.

### Using the Python Test Script
The provided `test_modbus.py` is your best friend. It constructs raw packets.
- **Modify it**: Change `test_read_holding_registers()` to ask for Address 100 (which might not exist) to see if you get an Exception Code `0x02` (Illegal Address).

### Common Exception Codes
If you get a response starting with `0x8...` (e.g., `0x83`), it's an error.
- `0x83 0x01`: Illegal Function (You sent a Function Code we don't support).
- `0x83 0x02`: Illegal Address (You asked for Register 1000, but we only have 50).
- `0x83 0x03`: Illegal Value (You asked for 200 registers, max is 125).

---

## 3. Code Walkthrough

### `modbus_tcp.c` -> `MB_ProcessPacket`
This is the brain.
1.  **Validation**: It checks if the packet is long enough.
2.  **Parsing**: It extracts the Header (TID, PID, Length, UID).
3.  **Dispatch**: It looks at `func_code` (Byte 7) and calls a helper function.
    - `MB_HandleReadHoldingRegisters`
    - `MB_HandleWriteSingleRegister`
    - etc.
4.  **Response**: It writes the answer into `tx_buf` and tells `main.c` how many bytes to send (`*tx_len`).

---

## 4. How to Expand (Adding Features)

Let's say you want to add **Function Code 0x05 (Write Single Coil)**.

### Step 1: Add the Macro
In `modbus_tcp.h`:
```c
#define MB_FC_WRITE_SINGLE_COIL 0x05
```

### Step 2: Add the Handler Prototype
In `modbus_tcp.c` (top):
```c
static void MB_HandleWriteSingleCoil(uint8_t *rx_buf, uint8_t *tx_buf, uint16_t *tx_len);
```

### Step 3: Add to Switch Case
In `MB_ProcessPacket`:
```c
switch (func_code) {
    // ... existing cases ...
    case MB_FC_WRITE_SINGLE_COIL:
        MB_HandleWriteSingleCoil(rx_buf, tx_buf, tx_len);
        break;
}
```

### Step 4: Implement the Handler
In `modbus_tcp.c` (bottom):
```c
static void MB_HandleWriteSingleCoil(uint8_t *rx_buf, uint8_t *tx_buf, uint16_t *tx_len)
{
    // 1. Parse Address and Value
    uint16_t addr = MB_GET_UINT16(rx_buf, 8);
    uint16_t val  = MB_GET_UINT16(rx_buf, 10);

    // 2. Validate (Coils are usually 0xFF00 for ON, 0x0000 for OFF)
    if (val != 0xFF00 && val != 0x0000) {
        MB_BuildException(tx_buf, tx_len, MB_FC_WRITE_SINGLE_COIL, MB_EX_ILLEGAL_DATA_VALUE);
        return;
    }

    // 3. Perform Action (You need a Coil Array in MB_RegisterFile first!)
    // g_regFile->coils[addr] = (val == 0xFF00);

    // 4. Build Response (Echo for Write Single)
    tx_buf[MB_TCP_FUNC_IDX] = MB_FC_WRITE_SINGLE_COIL;
    MB_SET_UINT16(tx_buf, 8, addr);
    MB_SET_UINT16(tx_buf, 10, val);
    *tx_len = 12;
}
```

## 5. Moving to Embedded
To run this on a microcontroller (STM32, ESP32):
1.  **Copy**: `modbus_tcp.h` and `modbus_tcp.c`.
2.  **Remove**: `main.c` (You don't need Linux sockets).
3.  **Network Stack**: Use LwIP or your WiFi library to get a buffer of bytes.
4.  **Call**: `MB_ProcessPacket(rx_buffer, len, ...)` inside your network callback.
