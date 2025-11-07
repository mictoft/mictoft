/**
 * @file webserver.c
 * @brief HTTP and WebSocket server implementation
 */

#include "webserver.h"
#include "auth.h"
#include "web_content.h"

#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include "lwip/tcp.h"
#include "FreeRTOS.h"
#include "task.h"

#include <string.h>
#include <stdio.h>
#include <stdlib.h>

/* Server state */
static int server_socket = -1;
static int client_socket = -1;
static bool server_running = false;
static bool websocket_active = false;
static TaskHandle_t server_task_handle = NULL;

/* Forward declarations */
static int parse_http_request(const char* buffer, int len, http_request_t* request);
static int handle_http_request(int sock, http_request_t* request, const char* body);
static int send_http_response(int sock, int status_code, const char* content_type,
                              const uint8_t* body, size_t body_len, const char* extra_headers);
static int handle_websocket_upgrade(int sock, http_request_t* request);
static int websocket_handshake(int sock, const char* key);
static int websocket_handle_frame(int sock);
static int websocket_send_frame(int sock, ws_frame_type_t opcode, const uint8_t* payload, size_t len);
static void websocket_close(int sock);

/**
 * @brief Base64 encoding for WebSocket handshake
 */
static const char base64_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static void base64_encode(const uint8_t* input, size_t len, char* output) {
    int i = 0, j = 0;
    uint8_t char_array_3[3];
    uint8_t char_array_4[4];

    while (len--) {
        char_array_3[i++] = *(input++);
        if (i == 3) {
            char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
            char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
            char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);
            char_array_4[3] = char_array_3[2] & 0x3f;

            for (i = 0; i < 4; i++)
                output[j++] = base64_chars[char_array_4[i]];
            i = 0;
        }
    }

    if (i) {
        for (int k = i; k < 3; k++)
            char_array_3[k] = '\0';

        char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
        char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
        char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);

        for (int k = 0; k < i + 1; k++)
            output[j++] = base64_chars[char_array_4[k]];

        while (i++ < 3)
            output[j++] = '=';
    }
    output[j] = '\0';
}

/**
 * @brief SHA-1 hash for WebSocket handshake
 * Simplified implementation - in production use mbedTLS
 */
extern void mbedtls_sha1(const unsigned char *input, size_t ilen, unsigned char output[20]);

static void sha1_hash(const char* input, uint8_t* output) {
    /* For production, use mbedTLS sha1 function */
    /* This is a placeholder - you MUST implement proper SHA-1 */
    #ifdef USE_MBEDTLS
        mbedtls_sha1((const unsigned char*)input, strlen(input), output);
    #else
        /* Simple placeholder for compilation - NOT SECURE */
        /* TODO: Implement or link proper SHA-1 */
        memset(output, 0xAB, 20);  /* Placeholder */
    #endif
}

/**
 * @brief Parse HTTP request
 */
static int parse_http_request(const char* buffer, int len, http_request_t* request) {
    memset(request, 0, sizeof(http_request_t));

    /* Parse request line */
    char method[16] = {0};
    char uri[512] = {0};
    char version[16] = {0};

    if (sscanf(buffer, "%15s %511s %15s", method, uri, version) != 3) {
        return -1;
    }

    /* Parse method */
    if (strcmp(method, "GET") == 0) {
        request->method = HTTP_METHOD_GET;
    } else if (strcmp(method, "POST") == 0) {
        request->method = HTTP_METHOD_POST;
    } else if (strcmp(method, "HEAD") == 0) {
        request->method = HTTP_METHOD_HEAD;
    } else if (strcmp(method, "OPTIONS") == 0) {
        request->method = HTTP_METHOD_OPTIONS;
    } else {
        request->method = HTTP_METHOD_UNKNOWN;
    }

    /* Parse path and query */
    char* query_start = strchr(uri, '?');
    if (query_start) {
        *query_start = '\0';
        strncpy(request->query, query_start + 1, sizeof(request->query) - 1);
    }
    strncpy(request->path, uri, sizeof(request->path) - 1);

    /* Default to /index.html if root */
    if (strcmp(request->path, "/") == 0) {
        strcpy(request->path, "/index.html");
    }

    /* Parse headers */
    const char* line = buffer;
    while ((line = strchr(line, '\n')) != NULL) {
        line++;
        if (*line == '\r' || *line == '\n') break;

        /* Content-Length */
        if (strncasecmp(line, "Content-Length:", 15) == 0) {
            request->content_length = atoi(line + 15);
        }
        /* Connection: Upgrade */
        else if (strncasecmp(line, "Connection:", 11) == 0) {
            if (strcasestr(line + 11, "Upgrade")) {
                request->connection_upgrade = true;
            }
        }
        /* Upgrade: websocket */
        else if (strncasecmp(line, "Upgrade:", 8) == 0) {
            if (strcasestr(line + 8, "websocket")) {
                request->websocket_upgrade = true;
            }
        }
        /* Sec-WebSocket-Key */
        else if (strncasecmp(line, "Sec-WebSocket-Key:", 18) == 0) {
            const char* key_start = line + 18;
            while (*key_start == ' ') key_start++;
            const char* key_end = strchr(key_start, '\r');
            if (!key_end) key_end = strchr(key_start, '\n');
            if (key_end) {
                int key_len = key_end - key_start;
                if (key_len > 0 && key_len < (int)sizeof(request->websocket_key)) {
                    strncpy(request->websocket_key, key_start, key_len);
                    request->websocket_key[key_len] = '\0';
                }
            }
        }
        /* Cookie for session */
        else if (strncasecmp(line, "Cookie:", 7) == 0) {
            const char* cookie = strstr(line + 7, "SESSION_TOKEN=");
            if (cookie) {
                cookie += 14;  /* length of "SESSION_TOKEN=" */
                const char* end = cookie;
                while (*end && *end != ';' && *end != '\r' && *end != '\n') end++;
                int token_len = end - cookie;
                if (token_len > 0 && token_len < (int)sizeof(request->session_token)) {
                    strncpy(request->session_token, cookie, token_len);
                    request->session_token[token_len] = '\0';
                }
            }
        }
    }

    return 0;
}

/**
 * @brief Send HTTP response
 */
static int send_http_response(int sock, int status_code, const char* content_type,
                              const uint8_t* body, size_t body_len, const char* extra_headers) {
    char header[512];
    const char* status_text = "OK";

    switch (status_code) {
        case 200: status_text = "OK"; break;
        case 204: status_text = "No Content"; break;
        case 301: status_text = "Moved Permanently"; break;
        case 302: status_text = "Found"; break;
        case 400: status_text = "Bad Request"; break;
        case 401: status_text = "Unauthorized"; break;
        case 403: status_text = "Forbidden"; break;
        case 404: status_text = "Not Found"; break;
        case 500: status_text = "Internal Server Error"; break;
    }

    int header_len = snprintf(header, sizeof(header),
        "HTTP/1.1 %d %s\r\n"
        "Server: EmbeddedWS/1.0\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %u\r\n"
        "%s"
        "Connection: keep-alive\r\n"
        "\r\n",
        status_code, status_text,
        content_type ? content_type : "text/plain",
        (unsigned int)body_len,
        extra_headers ? extra_headers : ""
    );

    /* Send header */
    if (send(sock, header, header_len, 0) < 0) {
        return -1;
    }

    /* Send body */
    if (body && body_len > 0) {
        if (send(sock, body, body_len, 0) < 0) {
            return -1;
        }
    }

    return 0;
}

/**
 * @brief Handle HTTP POST to /login
 */
static int handle_login(int sock, const char* body, uint32_t client_ip) {
    /* Parse form data: username=xxx&password=yyy */
    char username[64] = {0};
    char password[64] = {0};

    const char* user_start = strstr(body, "username=");
    const char* pass_start = strstr(body, "password=");

    if (user_start) {
        user_start += 9;  /* length of "username=" */
        const char* user_end = strchr(user_start, '&');
        if (!user_end) user_end = user_start + strlen(user_start);
        int len = user_end - user_start;
        if (len > 0 && len < (int)sizeof(username)) {
            strncpy(username, user_start, len);
        }
    }

    if (pass_start) {
        pass_start += 9;  /* length of "password=" */
        const char* pass_end = strchr(pass_start, '&');
        if (!pass_end) pass_end = pass_start + strlen(pass_start);
        int len = pass_end - pass_start;
        if (len > 0 && len < (int)sizeof(password)) {
            strncpy(password, pass_start, len);
        }
    }

    /* Authenticate */
    const char* token = auth_login(username, password, client_ip);

    if (token) {
        /* Success - send redirect with session cookie */
        char extra_headers[256];
        snprintf(extra_headers, sizeof(extra_headers),
            "Set-Cookie: SESSION_TOKEN=%s; Path=/; HttpOnly\r\n"
            "Location: /main.html\r\n",
            token);

        const char* success_body = "SESSION_TOKEN=";
        char response[128];
        snprintf(response, sizeof(response), "%s%s", success_body, token);

        return send_http_response(sock, 200, "text/plain",
                                 (const uint8_t*)response, strlen(response), extra_headers);
    } else {
        /* Failure */
        const char* error_msg = "Invalid credentials";
        return send_http_response(sock, 401, "text/plain",
                                 (const uint8_t*)error_msg, strlen(error_msg), NULL);
    }
}

/**
 * @brief Handle HTTP request
 */
static int handle_http_request(int sock, http_request_t* request, const char* body) {
    /* Handle WebSocket upgrade */
    if (request->connection_upgrade && request->websocket_upgrade) {
        return handle_websocket_upgrade(sock, request);
    }

    /* Handle login POST */
    if (request->method == HTTP_METHOD_POST && strcmp(request->path, "/login") == 0) {
        return handle_login(sock, body, request->client_ip);
    }

    /* Handle OPTIONS (CORS preflight) */
    if (request->method == HTTP_METHOD_OPTIONS) {
        return send_http_response(sock, 204, NULL, NULL, 0,
            "Access-Control-Allow-Origin: *\r\n"
            "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
            "Access-Control-Allow-Headers: Content-Type\r\n");
    }

    /* Serve static content */
    if (request->method == HTTP_METHOD_GET || request->method == HTTP_METHOD_HEAD) {
        const web_content_t* content = web_content_find(request->path);

        if (content) {
            /* Check authentication for protected pages */
            if (strcmp(request->path, "/main.html") == 0) {
                if (!auth_validate_session(request->session_token, request->client_ip)) {
                    /* Not authenticated - redirect to login */
                    return send_http_response(sock, 302, "text/html", NULL, 0,
                        "Location: /\r\n");
                }
            }

            /* Send content */
            if (request->method == HTTP_METHOD_GET) {
                return send_http_response(sock, 200, content->mime_type,
                                         content->data, content->length, NULL);
            } else {
                /* HEAD request - no body */
                return send_http_response(sock, 200, content->mime_type, NULL, 0, NULL);
            }
        } else {
            /* 404 Not Found */
            const char* not_found = "<html><body><h1>404 Not Found</h1></body></html>";
            return send_http_response(sock, 404, "text/html",
                                     (const uint8_t*)not_found, strlen(not_found), NULL);
        }
    }

    /* Method not allowed */
    const char* error_msg = "Method not allowed";
    return send_http_response(sock, 405, "text/plain",
                             (const uint8_t*)error_msg, strlen(error_msg), NULL);
}

/**
 * @brief WebSocket handshake
 */
static int websocket_handshake(int sock, const char* key) {
    /* Concatenate key with GUID */
    char accept_key[256];
    snprintf(accept_key, sizeof(accept_key), "%s%s", key, WEBSOCKET_GUID);

    /* SHA-1 hash */
    uint8_t hash[20];
    sha1_hash(accept_key, hash);

    /* Base64 encode */
    char accept_base64[32];
    base64_encode(hash, 20, accept_base64);

    /* Send handshake response */
    char response[512];
    int len = snprintf(response, sizeof(response),
        "HTTP/1.1 101 Switching Protocols\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        "Sec-WebSocket-Accept: %s\r\n"
        "\r\n",
        accept_base64);

    if (send(sock, response, len, 0) < 0) {
        return -1;
    }

    websocket_active = true;
    return 0;
}

/**
 * @brief Handle WebSocket upgrade
 */
static int handle_websocket_upgrade(int sock, http_request_t* request) {
    /* Validate session for WebSocket */
    if (!auth_validate_session(request->session_token, request->client_ip)) {
        const char* error_msg = "Unauthorized";
        return send_http_response(sock, 401, "text/plain",
                                 (const uint8_t*)error_msg, strlen(error_msg), NULL);
    }

    /* Perform WebSocket handshake */
    if (strlen(request->websocket_key) == 0) {
        return -1;
    }

    return websocket_handshake(sock, request->websocket_key);
}

/**
 * @brief Parse WebSocket frame
 */
static int websocket_parse_frame(const uint8_t* buffer, size_t len, ws_frame_t* frame) {
    if (len < 2) return -1;

    frame->fin = (buffer[0] & 0x80) != 0;
    frame->opcode = (ws_frame_type_t)(buffer[0] & 0x0F);
    frame->masked = (buffer[1] & 0x80) != 0;

    uint64_t payload_len = buffer[1] & 0x7F;
    size_t header_len = 2;

    if (payload_len == 126) {
        if (len < 4) return -1;
        payload_len = (buffer[2] << 8) | buffer[3];
        header_len = 4;
    } else if (payload_len == 127) {
        if (len < 10) return -1;
        payload_len = 0;
        for (int i = 0; i < 8; i++) {
            payload_len = (payload_len << 8) | buffer[2 + i];
        }
        header_len = 10;
    }

    frame->payload_len = payload_len;

    if (frame->masked) {
        if (len < header_len + 4) return -1;
        memcpy(frame->mask_key, buffer + header_len, 4);
        header_len += 4;
    }

    if (len < header_len + payload_len) return -1;

    frame->payload = (uint8_t*)(buffer + header_len);

    /* Unmask payload if masked */
    if (frame->masked) {
        for (uint64_t i = 0; i < payload_len; i++) {
            frame->payload[i] ^= frame->mask_key[i % 4];
        }
    }

    return header_len + payload_len;
}

/**
 * @brief Handle WebSocket frame
 */
static int websocket_handle_frame(int sock) {
    uint8_t buffer[WEBSOCKET_MAX_FRAME_SIZE];
    int received = recv(sock, buffer, sizeof(buffer), 0);

    if (received <= 0) {
        return -1;
    }

    ws_frame_t frame;
    int frame_len = websocket_parse_frame(buffer, received, &frame);

    if (frame_len < 0) {
        return -1;
    }

    /* Handle different frame types */
    switch (frame.opcode) {
        case WS_FRAME_TEXT:
        case WS_FRAME_BINARY:
            /* Echo back the message */
            websocket_send_frame(sock, frame.opcode, frame.payload, frame.payload_len);
            break;

        case WS_FRAME_PING:
            /* Respond with pong */
            websocket_send_frame(sock, WS_FRAME_PONG, frame.payload, frame.payload_len);
            break;

        case WS_FRAME_CLOSE:
            /* Close connection */
            websocket_send_frame(sock, WS_FRAME_CLOSE, NULL, 0);
            return -1;

        default:
            break;
    }

    return 0;
}

/**
 * @brief Send WebSocket frame
 */
static int websocket_send_frame(int sock, ws_frame_type_t opcode, const uint8_t* payload, size_t len) {
    uint8_t header[10];
    int header_len = 0;

    /* FIN bit and opcode */
    header[0] = 0x80 | (opcode & 0x0F);
    header_len = 1;

    /* Payload length */
    if (len < 126) {
        header[1] = len;
        header_len = 2;
    } else if (len < 65536) {
        header[1] = 126;
        header[2] = (len >> 8) & 0xFF;
        header[3] = len & 0xFF;
        header_len = 4;
    } else {
        header[1] = 127;
        for (int i = 0; i < 8; i++) {
            header[2 + i] = (len >> (56 - i * 8)) & 0xFF;
        }
        header_len = 10;
    }

    /* Server frames are not masked */

    /* Send header */
    if (send(sock, header, header_len, 0) < 0) {
        return -1;
    }

    /* Send payload */
    if (payload && len > 0) {
        if (send(sock, payload, len, 0) < 0) {
            return -1;
        }
    }

    return len;
}

/**
 * @brief Web server task
 */
void webserver_task(void* pvParameters) {
    (void)pvParameters;

    struct sockaddr_in server_addr, client_addr;
    socklen_t client_addr_len = sizeof(client_addr);

    /* Create socket */
    server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket < 0) {
        vTaskDelete(NULL);
        return;
    }

    /* Set socket options */
    int opt = 1;
    setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    /* Bind */
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(WEBSERVER_PORT);

    if (bind(server_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        close(server_socket);
        vTaskDelete(NULL);
        return;
    }

    /* Listen */
    if (listen(server_socket, WEBSERVER_BACKLOG) < 0) {
        close(server_socket);
        vTaskDelete(NULL);
        return;
    }

    server_running = true;

    /* Main server loop */
    while (server_running) {
        /* Accept connection */
        client_socket = accept(server_socket, (struct sockaddr*)&client_addr, &client_addr_len);

        if (client_socket < 0) {
            if (server_running) {
                vTaskDelay(pdMS_TO_TICKS(100));
            }
            continue;
        }

        uint32_t client_ip = client_addr.sin_addr.s_addr;
        websocket_active = false;

        /* Handle client */
        while (1) {
            char buffer[WEBSERVER_BUFFER_SIZE];
            int received = recv(client_socket, buffer, sizeof(buffer) - 1, 0);

            if (received <= 0) {
                break;
            }

            if (websocket_active) {
                /* Handle WebSocket frame */
                if (websocket_handle_frame(client_socket) < 0) {
                    break;
                }
            } else {
                /* Handle HTTP request */
                buffer[received] = '\0';

                http_request_t request;
                request.client_ip = client_ip;

                if (parse_http_request(buffer, received, &request) == 0) {
                    /* Find body start */
                    const char* body = strstr(buffer, "\r\n\r\n");
                    if (body) body += 4;

                    if (handle_http_request(client_socket, &request, body) < 0) {
                        break;
                    }

                    /* If upgraded to WebSocket, continue in WebSocket mode */
                    if (!websocket_active) {
                        /* HTTP connection handled, close or keep-alive */
                        break;
                    }
                } else {
                    break;
                }
            }
        }

        /* Close client connection */
        close(client_socket);
        client_socket = -1;
        websocket_active = false;
    }

    /* Cleanup */
    if (client_socket >= 0) {
        close(client_socket);
    }
    close(server_socket);
    server_socket = -1;

    vTaskDelete(NULL);
}

/**
 * @brief Initialize web server
 */
int webserver_init(void) {
    auth_init();

    /* Create server task */
    BaseType_t result = xTaskCreate(
        webserver_task,
        "WebServer",
        WEBSERVER_TASK_STACK_SIZE,
        NULL,
        WEBSERVER_TASK_PRIORITY,
        &server_task_handle
    );

    return (result == pdPASS) ? 0 : -1;
}

/**
 * @brief Stop web server
 */
void webserver_stop(void) {
    server_running = false;

    if (server_task_handle) {
        vTaskDelete(server_task_handle);
        server_task_handle = NULL;
    }

    if (client_socket >= 0) {
        close(client_socket);
        client_socket = -1;
    }

    if (server_socket >= 0) {
        close(server_socket);
        server_socket = -1;
    }
}

/**
 * @brief Send data via WebSocket
 */
int webserver_ws_send(const uint8_t* data, size_t len, bool is_binary) {
    if (!websocket_active || client_socket < 0) {
        return -1;
    }

    ws_frame_type_t opcode = is_binary ? WS_FRAME_BINARY : WS_FRAME_TEXT;
    return websocket_send_frame(client_socket, opcode, data, len);
}

/**
 * @brief Check WebSocket connection status
 */
bool webserver_ws_is_connected(void) {
    return websocket_active;
}
