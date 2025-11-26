#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
    typedef int socklen_t;
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
    typedef int SOCKET;
#endif

#include "modbus_tcp.h"

#define SERVER_PORT 5020
#define BUFFER_SIZE 260 /* Modbus TCP Max ADU = 260 bytes */

/* Dummy Data */
uint16_t ServerRegisters[50];
uint16_t InputRegisters[10];

void init_data() {
    /* Populate with some recognizable data */
    for (int i = 0; i < 50; i++) {
        ServerRegisters[i] = 1000 + i;
    }
    ServerRegisters[0] = 0x1234;
    ServerRegisters[1] = 0xDEAD;
    ServerRegisters[2] = 0xBEEF;
}

int main() {
    printf("Starting TinyModbusTCP Server...\n");

#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        fprintf(stderr, "WSAStartup failed.\n");
        return 1;
    }
#endif

    /* 1. Initialize Modbus Library */
    init_data();
    MB_RegisterFile regFile;
    regFile.holdingRegisters = ServerRegisters;
    regFile.numHoldingRegisters = 50;
    regFile.inputRegisters = InputRegisters;
    regFile.numInputRegisters = 10;
    
    MB_Init(&regFile);

    /* 2. Setup TCP Server */
    SOCKET server_fd, client_fd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == INVALID_SOCKET) {
        perror("Socket creation failed");
        return 1;
    }

    /* Allow address reuse */
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, (char *)&opt, sizeof(opt));

    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(SERVER_PORT);

    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
        perror("Bind failed");
        closesocket(server_fd);
        return 1;
    }

    if (listen(server_fd, 3) == SOCKET_ERROR) {
        perror("Listen failed");
        closesocket(server_fd);
        return 1;
    }

    printf("Listening on port %d...\n", SERVER_PORT);

    /* 3. Main Loop */
    uint8_t rx_buffer[BUFFER_SIZE];
    uint8_t tx_buffer[BUFFER_SIZE];
    uint16_t tx_len;

    while (1) {
        printf("Waiting for connection...\n");
        client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);
        if (client_fd == INVALID_SOCKET) {
            perror("Accept failed");
            continue;
        }

        printf("Client connected: %s\n", inet_ntoa(client_addr.sin_addr));

        while (1) {
            int bytes_read = recv(client_fd, (char *)rx_buffer, BUFFER_SIZE, 0);
            if (bytes_read <= 0) {
                printf("Client disconnected or error.\n");
                break;
            }

            printf("Received %d bytes.\n", bytes_read);

            /* Process Packet */
            if (MB_ProcessPacket(rx_buffer, (uint16_t)bytes_read, tx_buffer, &tx_len) == 0) {
                send(client_fd, (char *)tx_buffer, tx_len, 0);
                printf("Sent response: %d bytes.\n", tx_len);
            } else {
                printf("Packet ignored or invalid.\n");
            }
        }

        closesocket(client_fd);
    }

    closesocket(server_fd);
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
