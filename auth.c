/**
 * @file auth.c
 * @brief Authentication and session management implementation
 */

#include "auth.h"
#include <string.h>
#include <stdio.h>

/* Static credentials (stored in firmware) */
#define DEFAULT_USERNAME "admin"
#define DEFAULT_PASSWORD "password"

/* Single session for v1.0 (single client) */
static session_t current_session = {0};

/* Simple RNG state for token generation */
static uint32_t rng_state = 0x12345678;

/**
 * @brief Simple pseudo-random number generator
 */
static uint32_t simple_rand(void) {
    rng_state = rng_state * 1103515245 + 12345;
    return (rng_state >> 16) & 0x7FFF;
}

/**
 * @brief Generate random session token
 */
static void generate_token(char* token, size_t len) {
    const char charset[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    for (size_t i = 0; i < len; i++) {
        token[i] = charset[simple_rand() % (sizeof(charset) - 1)];
    }
    token[len] = '\0';
}

/**
 * @brief Get current system tick count (FreeRTOS)
 */
extern uint32_t xTaskGetTickCount(void);

static uint32_t get_current_time(void) {
    /* Convert FreeRTOS ticks to seconds (assuming 1000 Hz tick rate) */
    return xTaskGetTickCount() / 1000;
}

void auth_init(void) {
    memset(&current_session, 0, sizeof(session_t));

    /* Seed RNG with some entropy (in real implementation, use hardware RNG) */
    rng_state = get_current_time() ^ 0xABCDEF01;
}

const char* auth_login(const char* username, const char* password, uint32_t client_ip) {
    /* Validate credentials */
    if (username == NULL || password == NULL) {
        return NULL;
    }

    if (strcmp(username, DEFAULT_USERNAME) != 0 ||
        strcmp(password, DEFAULT_PASSWORD) != 0) {
        return NULL;
    }

    /* Invalidate any existing session */
    if (current_session.active) {
        auth_logout(current_session.token);
    }

    /* Create new session */
    generate_token(current_session.token, SESSION_TOKEN_SIZE);
    current_session.timestamp = get_current_time();
    current_session.active = true;
    current_session.client_ip = client_ip;

    return current_session.token;
}

bool auth_validate_session(const char* token, uint32_t client_ip) {
    if (token == NULL || !current_session.active) {
        return false;
    }

    /* Check token match */
    if (strcmp(token, current_session.token) != 0) {
        return false;
    }

    /* Check IP binding */
    if (current_session.client_ip != client_ip) {
        return false;
    }

    /* Check session timeout */
    uint32_t current_time = get_current_time();
    if ((current_time - current_session.timestamp) > SESSION_TIMEOUT_SEC) {
        auth_logout(token);
        return false;
    }

    return true;
}

void auth_logout(const char* token) {
    if (token != NULL && strcmp(token, current_session.token) == 0) {
        memset(&current_session, 0, sizeof(session_t));
    }
}

void auth_update_session(const char* token) {
    if (token != NULL && strcmp(token, current_session.token) == 0) {
        current_session.timestamp = get_current_time();
    }
}

void auth_cleanup_sessions(void) {
    if (current_session.active) {
        uint32_t current_time = get_current_time();
        if ((current_time - current_session.timestamp) > SESSION_TIMEOUT_SEC) {
            memset(&current_session, 0, sizeof(session_t));
        }
    }
}
