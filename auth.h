/**
 * @file auth.h
 * @brief Authentication and session management for embedded WebServer
 *
 * Platform: NXP i.MX RT1050 (Arm Cortex-M7)
 * OS: FreeRTOS
 * Network: lwIP
 */

#ifndef AUTH_H
#define AUTH_H

#include <stdint.h>
#include <stdbool.h>

/* Session token size */
#define SESSION_TOKEN_SIZE 32

/* Session timeout in seconds */
#define SESSION_TIMEOUT_SEC 3600

/**
 * @brief Session structure for authenticated user
 */
typedef struct {
    char token[SESSION_TOKEN_SIZE + 1];
    uint32_t timestamp;
    bool active;
    uint32_t client_ip;
} session_t;

/**
 * @brief Initialize authentication system
 */
void auth_init(void);

/**
 * @brief Authenticate user with username and password
 *
 * @param username Username string
 * @param password Password string
 * @param client_ip Client IP address for session binding
 * @return Session token on success, NULL on failure
 */
const char* auth_login(const char* username, const char* password, uint32_t client_ip);

/**
 * @brief Validate session token
 *
 * @param token Session token to validate
 * @param client_ip Client IP address
 * @return true if valid, false otherwise
 */
bool auth_validate_session(const char* token, uint32_t client_ip);

/**
 * @brief Logout and invalidate session
 *
 * @param token Session token to invalidate
 */
void auth_logout(const char* token);

/**
 * @brief Update session activity timestamp
 *
 * @param token Session token
 */
void auth_update_session(const char* token);

/**
 * @brief Clean up expired sessions (call periodically)
 */
void auth_cleanup_sessions(void);

#endif /* AUTH_H */
