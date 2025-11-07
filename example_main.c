/**
 * @file example_main.c
 * @brief Example integration of WebServer with FreeRTOS and lwIP
 *
 * Platform: NXP i.MX RT1050 (Arm Cortex-M7)
 * OS: FreeRTOS
 * Network: lwIP
 */

#include "webserver.h"
#include "auth.h"

/* FreeRTOS includes */
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

/* lwIP includes */
#include "lwip/opt.h"
#include "lwip/init.h"
#include "lwip/netif.h"
#include "lwip/dhcp.h"
#include "lwip/ip_addr.h"
#include "lwip/timeouts.h"
#include "netif/ethernet.h"

/* MCU-specific includes (example for i.MX RT1050) */
#include "fsl_device_registers.h"
#include "fsl_enet.h"
#include "fsl_phy.h"
#include "board.h"
#include "pin_mux.h"
#include "clock_config.h"

#include <stdio.h>
#include <string.h>

/*******************************************************************************
 * Definitions
 ******************************************************************************/

#define EXAMPLE_ENET_BASE    ENET
#define EXAMPLE_PHY_ADDRESS  0x02U
#define NETIF_TASK_PRIORITY  2
#define NETIF_TASK_STACK_SIZE 1024

/*******************************************************************************
 * Variables
 ******************************************************************************/

static struct netif netif;
static phy_handle_t phyHandle;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/

static void netif_status_callback(struct netif *netif);
static void ethernet_init(void);
static void netif_task(void *pvParameters);

/*******************************************************************************
 * Code
 ******************************************************************************/

/**
 * @brief Network interface status callback
 */
static void netif_status_callback(struct netif *netif) {
    if (netif_is_up(netif)) {
        printf("Network interface is up\n");
        printf("IP Address: %s\n", ip4addr_ntoa(netif_ip4_addr(netif)));
        printf("Netmask: %s\n", ip4addr_ntoa(netif_ip4_netmask(netif)));
        printf("Gateway: %s\n", ip4addr_ntoa(netif_ip4_gw(netif)));
        printf("\nWebServer available at: http://%s\n", ip4addr_ntoa(netif_ip4_addr(netif)));
        printf("Login credentials: admin / password\n");
    } else {
        printf("Network interface is down\n");
    }
}

/**
 * @brief Initialize Ethernet hardware
 */
static void ethernet_init(void) {
    /* Initialize board-specific Ethernet configuration */
    /* This is platform-specific - adapt for your hardware */

    enet_config_t config;
    uint32_t sysClock;
    phy_config_t phyConfig;

    /* Get system clock */
    sysClock = CLOCK_GetFreq(kCLOCK_IpgClk);

    /* Initialize PHY */
    phyConfig.phyAddr = EXAMPLE_PHY_ADDRESS;
    phyConfig.autoNeg = true;

    /* Initialize ENET */
    ENET_GetDefaultConfig(&config);
    config.interrupt = 0;  /* Polling mode for simplicity */

    /* Note: Actual implementation requires proper buffer descriptors,
     * MAC address configuration, and integration with lwIP netif */
}

/**
 * @brief Network interface task
 */
static void netif_task(void *pvParameters) {
    (void)pvParameters;

    ip4_addr_t ipaddr, netmask, gw;

    /* Initialize lwIP */
    lwip_init();

    /* Start with DHCP */
    IP4_ADDR(&ipaddr, 0, 0, 0, 0);
    IP4_ADDR(&netmask, 0, 0, 0, 0);
    IP4_ADDR(&gw, 0, 0, 0, 0);

    /* Add network interface */
    /* Note: ethernetif_init is platform-specific - see lwIP examples */
    extern err_t ethernetif_init(struct netif *netif);

    netif_add(&netif, &ipaddr, &netmask, &gw, NULL, ethernetif_init, ethernet_input);
    netif_set_default(&netif);

    /* Set status callback */
    netif_set_status_callback(&netif, netif_status_callback);

    /* Start DHCP */
    netif_set_up(&netif);
    dhcp_start(&netif);

    printf("Starting DHCP...\n");

    /* Network task loop */
    while (1) {
        /* Process lwIP timers */
        sys_check_timeouts();

        /* Poll network interface (or use interrupt-driven approach) */
        /* ethernetif_input(&netif); */

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

/**
 * @brief Application initialization
 */
static void app_init(void) {
    /* Initialize hardware */
    BOARD_InitBootPins();
    BOARD_InitBootClocks();
    BOARD_InitDebugConsole();

    printf("\n");
    printf("*********************************************\n");
    printf("* Embedded WebServer with WebSocket        *\n");
    printf("* Platform: NXP i.MX RT1050                *\n");
    printf("* OS: FreeRTOS                             *\n");
    printf("* Network: lwIP                            *\n");
    printf("*********************************************\n\n");

    /* Initialize Ethernet */
    ethernet_init();
}

/**
 * @brief Example task demonstrating WebSocket communication
 */
static void example_ws_task(void *pvParameters) {
    (void)pvParameters;

    uint32_t counter = 0;

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(5000));

        /* Send periodic message if WebSocket is connected */
        if (webserver_ws_is_connected()) {
            char message[64];
            snprintf(message, sizeof(message), "Device heartbeat: %lu", counter++);

            if (webserver_ws_send((const uint8_t*)message, strlen(message), false) > 0) {
                printf("Sent WebSocket message: %s\n", message);
            }
        }
    }
}

/**
 * @brief Main function
 */
int main(void) {
    /* Initialize application */
    app_init();

    /* Create network interface task */
    xTaskCreate(netif_task, "NetIF", NETIF_TASK_STACK_SIZE, NULL,
                NETIF_TASK_PRIORITY, NULL);

    /* Initialize and start web server */
    /* The webserver_init() creates its own task */
    if (webserver_init() == 0) {
        printf("Web server initialized successfully\n");
    } else {
        printf("Failed to initialize web server\n");
    }

    /* Create example WebSocket communication task */
    xTaskCreate(example_ws_task, "WS_Example", 512, NULL, 1, NULL);

    /* Start FreeRTOS scheduler */
    vTaskStartScheduler();

    /* Should never reach here */
    while (1) {
        __NOP();
    }

    return 0;
}

/**
 * @brief FreeRTOS stack overflow hook
 */
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName) {
    (void)xTask;
    printf("STACK OVERFLOW: %s\n", pcTaskName);
    while (1) {
        __NOP();
    }
}

/**
 * @brief FreeRTOS malloc failed hook
 */
void vApplicationMallocFailedHook(void) {
    printf("MALLOC FAILED\n");
    while (1) {
        __NOP();
    }
}

/**
 * @brief FreeRTOS idle hook
 */
void vApplicationIdleHook(void) {
    /* Can be used for power management */
}

/**
 * @brief FreeRTOS tick hook
 */
void vApplicationTickHook(void) {
    /* Can be used for periodic tasks */
}
