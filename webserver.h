/**
 * @file webserver.h
 * @brief HTTP and WebSocket server for embedded systems
 *
 * Platform: NXP i.MX RT1050 (Arm Cortex-M7)
 * OS: FreeRTOS
 * Network: lwIP
 */

#ifndef WEBSERVER_H
#define WEBSERVER_H

#include <stdint.h>
#include <stdbool.h>

/* Server configuration */
#define WEBSERVER_PORT 80
#define WEBSERVER_BACKLOG 1
#define WEBSERVER_BUFFER_SIZE 2048
#define WEBSERVER_MAX_HEADER_SIZE 2048
#define WEBSERVER_TASK_STACK_SIZE 4096
#define WEBSERVER_TASK_PRIORITY 3

/* WebSocket configuration */
#define WEBSOCKET_GUID "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
#define WEBSOCKET_MAX_FRAME_SIZE 4096

/**
 * @brief HTTP request method
 */
typedef enum {
    HTTP_METHOD_GET,
    HTTP_METHOD_POST,
    HTTP_METHOD_HEAD,
    HTTP_METHOD_OPTIONS,
    HTTP_METHOD_UNKNOWN
} http_method_t;

/**
 * @brief HTTP request structure
 */
typedef struct {
    http_method_t method;
    char path[256];
    char query[256];
    int content_length;
    bool connection_upgrade;
    bool websocket_upgrade;
    char websocket_key[32];
    char session_token[64];
    uint32_t client_ip;
} http_request_t;

/**
 * @brief WebSocket frame types
 */
typedef enum {
    WS_FRAME_CONTINUATION = 0x0,
    WS_FRAME_TEXT = 0x1,
    WS_FRAME_BINARY = 0x2,
    WS_FRAME_CLOSE = 0x8,
    WS_FRAME_PING = 0x9,
    WS_FRAME_PONG = 0xA
} ws_frame_type_t;

/**
 * @brief WebSocket frame structure
 */
typedef struct {
    bool fin;
    ws_frame_type_t opcode;
    bool masked;
    uint64_t payload_len;
    uint8_t mask_key[4];
    uint8_t* payload;
} ws_frame_t;

/**
 * @brief Initialize and start the web server
 * @return 0 on success, negative on error
 */
int webserver_init(void);

/**
 * @brief Web server task (FreeRTOS task function)
 * @param pvParameters Task parameters (unused)
 */
void webserver_task(void* pvParameters);

/**
 * @brief Stop the web server
 */
void webserver_stop(void);

/**
 * @brief Send data to connected WebSocket client
 * @param data Data to send
 * @param len Data length
 * @param is_binary true for binary frame, false for text
 * @return Number of bytes sent, negative on error
 */
int webserver_ws_send(const uint8_t* data, size_t len, bool is_binary);

/**
 * @brief Check if WebSocket client is connected
 * @return true if connected, false otherwise
 */
bool webserver_ws_is_connected(void);

#endif /* WEBSERVER_H */
