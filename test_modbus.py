import socket
import struct
import time

SERVER_IP = '127.0.0.1'
SERVER_PORT = 5020

def send_packet(sock, tid, pid, uid, func, data):
    length = 1 + len(data) # UID + PDU
    header = struct.pack('>HHHB', tid, pid, length, uid)
    pdu = struct.pack('B', func) + data
    packet = header + pdu
    sock.send(packet)
    return packet

def receive_response(sock):
    header = sock.recv(7)
    if not header:
        return None, None
    tid, pid, length, uid = struct.unpack('>HHHB', header)
    pdu = sock.recv(length - 1) # Length includes UID
    return header, pdu

def test_read_holding_registers():
    print("Testing Read Holding Registers (0x03)...")
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.connect((SERVER_IP, SERVER_PORT))
    
    # Read 3 registers starting at 0
    # TID=1, PID=0, UID=1, FC=3, Addr=0, Quant=3
    send_packet(s, 1, 0, 1, 3, struct.pack('>HH', 0, 3))
    
    header, pdu = receive_response(s)
    if pdu:
        fc = pdu[0]
        byte_count = pdu[1]
        vals = struct.unpack('>HHH', pdu[2:])
        print(f"Response: FC={fc}, Bytes={byte_count}, Values={vals}")
        if vals[0] == 0x1234 and vals[1] == 0xDEAD:
            print("PASS: Data matches expected.")
        else:
            print("FAIL: Data mismatch.")
    else:
        print("FAIL: No response.")
    s.close()

def test_write_single_register():
    print("\nTesting Write Single Register (0x06)...")
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.connect((SERVER_IP, SERVER_PORT))
    
    # Write 0xCAFE to address 5
    send_packet(s, 2, 0, 1, 6, struct.pack('>HH', 5, 0xCAFE))
    
    header, pdu = receive_response(s)
    if pdu:
        fc = pdu[0]
        addr, val = struct.unpack('>HH', pdu[1:])
        print(f"Response: FC={fc}, Addr={addr}, Val={hex(val)}")
        if val == 0xCAFE:
            print("PASS: Write confirmed.")
        else:
            print("FAIL: Write mismatch.")
    else:
        print("FAIL: No response.")
    s.close()

    # Verify with Read
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.connect((SERVER_IP, SERVER_PORT))
    send_packet(s, 3, 0, 1, 3, struct.pack('>HH', 5, 1))
    header, pdu = receive_response(s)
    val = struct.unpack('>H', pdu[2:])[0]
    if val == 0xCAFE:
        print("PASS: Read back verified.")
    else:
        print(f"FAIL: Read back {hex(val)}")
    s.close()

if __name__ == "__main__":
    try:
        test_read_holding_registers()
        test_write_single_register()
    except Exception as e:
        print(f"Error: {e}")
