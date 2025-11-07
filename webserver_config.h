/**
 * @file webserver_config.h
 * @brief Configuration options for the embedded WebServer
 *
 * Edit this file to customize server behavior for your application
 */

#ifndef WEBSERVER_CONFIG_H
#define WEBSERVER_CONFIG_H

/*******************************************************************************
 * Server Configuration
 ******************************************************************************/

/* Server port (default: 80 for HTTP) */
#define WEBSERVER_PORT 80

/* Maximum number of queued connections */
#define WEBSERVER_BACKLOG 1

/* Buffer size for HTTP requests/responses */
#define WEBSERVER_BUFFER_SIZE 2048

/* Maximum HTTP header size */
#define WEBSERVER_MAX_HEADER_SIZE 2048

/*******************************************************************************
 * FreeRTOS Task Configuration
 ******************************************************************************/

/* WebServer task stack size (in words) */
#define WEBSERVER_TASK_STACK_SIZE 4096

/* WebServer task priority (0 = lowest) */
#define WEBSERVER_TASK_PRIORITY 3

/*******************************************************************************
 * WebSocket Configuration
 ******************************************************************************/

/* Maximum WebSocket frame size */
#define WEBSOCKET_MAX_FRAME_SIZE 4096

/* WebSocket GUID (RFC 6455 - DO NOT CHANGE) */
#define WEBSOCKET_GUID "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"

/* Enable WebSocket ping/pong keepalive */
#define WEBSOCKET_ENABLE_KEEPALIVE 1

/* WebSocket keepalive interval (seconds) */
#define WEBSOCKET_KEEPALIVE_INTERVAL 30

/*******************************************************************************
 * Authentication Configuration
 ******************************************************************************/

/* Session token size (characters) */
#define SESSION_TOKEN_SIZE 32

/* Session timeout (seconds) */
#define SESSION_TIMEOUT_SEC 3600

/* Maximum failed login attempts before lockout */
#define MAX_LOGIN_ATTEMPTS 5

/* Lockout duration after max failed attempts (seconds) */
#define LOCKOUT_DURATION_SEC 300

/*******************************************************************************
 * Security Configuration
 ******************************************************************************/

/* Enable HTTPS/TLS (requires mbedTLS) */
#define WEBSERVER_ENABLE_TLS 0

/* TLS port (default: 443 for HTTPS) */
#define WEBSERVER_TLS_PORT 443

/* Enable HTTP to HTTPS redirect */
#define WEBSERVER_REDIRECT_TO_HTTPS 0

/*******************************************************************************
 * Debugging Configuration
 ******************************************************************************/

/* Enable debug output */
#define WEBSERVER_DEBUG 1

/* Debug output function */
#if WEBSERVER_DEBUG
    #include <stdio.h>
    #define WEBSERVER_LOG(fmt, ...) printf("[WebServer] " fmt "\n", ##__VA_ARGS__)
    #define WEBSERVER_ERROR(fmt, ...) printf("[WebServer ERROR] " fmt "\n", ##__VA_ARGS__)
#else
    #define WEBSERVER_LOG(fmt, ...)
    #define WEBSERVER_ERROR(fmt, ...)
#endif

/*******************************************************************************
 * Feature Flags
 ******************************************************************************/

/* Enable static content caching */
#define WEBSERVER_ENABLE_CACHE 1

/* Enable compression (gzip) */
#define WEBSERVER_ENABLE_COMPRESSION 0

/* Enable CORS headers */
#define WEBSERVER_ENABLE_CORS 1

/* CORS allowed origins (use "*" for all) */
#define WEBSERVER_CORS_ORIGIN "*"

/*******************************************************************************
 * Performance Tuning
 ******************************************************************************/

/* TCP send timeout (milliseconds) */
#define TCP_SEND_TIMEOUT_MS 5000

/* TCP receive timeout (milliseconds) */
#define TCP_RECV_TIMEOUT_MS 5000

/* Enable TCP keepalive */
#define TCP_ENABLE_KEEPALIVE 1

/* TCP keepalive idle time (seconds) */
#define TCP_KEEPALIVE_IDLE_SEC 60

/*******************************************************************************
 * Memory Management
 ******************************************************************************/

/* Maximum concurrent connections (v1.0 = 1) */
#define MAX_CONCURRENT_CONNECTIONS 1

/* HTTP request pool size */
#define HTTP_REQUEST_POOL_SIZE 2

/* WebSocket frame pool size */
#define WEBSOCKET_FRAME_POOL_SIZE 4

/*******************************************************************************
 * Platform-Specific Configuration
 ******************************************************************************/

/* Use hardware random number generator */
#define USE_HARDWARE_RNG 0

/* Use mbedTLS for cryptographic functions */
#define USE_MBEDTLS 0

/* Use hardware acceleration for crypto */
#define USE_CRYPTO_HARDWARE_ACCEL 0

/*******************************************************************************
 * Application-Specific Configuration
 ******************************************************************************/

/* Device name (shown in web interface) */
#define DEVICE_NAME "i.MX RT1050 WebServer"

/* Firmware version string */
#define FIRMWARE_VERSION "1.0.0"

/* Enable device statistics API */
#define ENABLE_DEVICE_STATS 1

/* Enable configuration API */
#define ENABLE_CONFIG_API 0

#endif /* WEBSERVER_CONFIG_H */
