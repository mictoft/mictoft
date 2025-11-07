# Quick Start Guide

Get the Embedded WebServer running in 15 minutes!

## Prerequisites

- NXP i.MX RT1050 evaluation board (EVK)
- USB cable for debugging
- Ethernet cable
- Network with DHCP server
- MCUXpresso IDE (or ARM GCC toolchain)
- Python 3.x

## Step-by-Step Setup

### 1. Hardware Setup (2 minutes)

```
1. Connect Ethernet cable to the EVK board
2. Connect USB debug cable to your computer
3. Power on the board
```

### 2. Generate Web Content (1 minute)

```bash
cd mictoft
python3 generate_web_content.py
```

You should see:
```
Generated web_content.h successfully
Embedded 2 files
Total embedded content size: 17458 bytes (17.05 KB)
```

### 3. Create New MCUXpresso Project (5 minutes)

**Option A: Import Existing Project**
1. File → Import → Existing Projects
2. Select the `mictoft` directory
3. Skip to step 4

**Option B: Create New Project**
1. File → New → Project → C/C++ Project
2. Select "MCUXpresso IDE Project"
3. Choose Board: MIMXRT1050-EVK
4. Select "lwip_dhcp_freertos" example as base
5. Project name: "webserver_app"
6. Click Finish

### 4. Add WebServer Files (2 minutes)

Copy these files to your project `source` folder:
- `auth.c`
- `auth.h`
- `webserver.c`
- `webserver.h`
- `web_content.h`
- `webserver_config.h`

Right-click project → Refresh

### 5. Modify main.c (3 minutes)

Replace your main.c content with `example_main.c`, or add to existing main:

```c
#include "webserver.h"

int main(void) {
    /* Your existing hardware init */
    BOARD_InitBootPins();
    BOARD_InitBootClocks();
    BOARD_InitDebugConsole();

    /* Your existing network init */
    // ... DHCP setup code ...

    /* Add this: Start WebServer */
    webserver_init();

    /* Start scheduler */
    vTaskStartScheduler();

    while(1);
}
```

### 6. Configure lwIP (2 minutes)

Edit `lwipopts.h` in your project:

```c
/* Ensure these are enabled */
#define LWIP_SOCKET                     1
#define LWIP_DHCP                       1
#define LWIP_TCP                        1

/* Recommended values */
#define MEMP_NUM_TCP_PCB                8
#define TCP_MSS                         1460
#define TCP_WND                         (8*TCP_MSS)
```

### 7. Build and Flash (2 minutes)

```
1. Project → Build All (Ctrl+B)
2. Wait for build to complete
3. Run → Debug (F11)
4. Click Resume to run
```

### 8. Access the WebServer (3 minutes)

**Find the IP Address:**
Open Serial Terminal (115200 baud) and look for:
```
Network interface is up
IP Address: 192.168.1.100
...
WebServer available at: http://192.168.1.100
```

**Access the Web Interface:**
1. Open browser: `http://192.168.1.100`
2. Login page appears
3. Enter credentials:
   - Username: `admin`
   - Password: `password`
4. Click "Connect" on WebSocket page
5. Type message and click "Send"

## Verify It's Working

You should see:
- ✅ Login page loads instantly
- ✅ Login succeeds with correct credentials
- ✅ WebSocket page appears after login
- ✅ "Connect" button establishes WebSocket
- ✅ Messages are echoed back in console
- ✅ Green status indicator shows "Connected"

## Test the WebSocket

Try these:
```
Type: "Hello Device!"
Result: See echo in console

Type: "Test 123"
Result: See echo in console

Check status:
Messages Sent: 2
Messages Received: 2
```

## Troubleshooting

### Can't compile?

**Error: Cannot find web_content.h**
```bash
# Run this in project directory:
python3 generate_web_content.py
```

**Error: lwIP socket functions undefined**
```c
// Add to lwipopts.h:
#define LWIP_SOCKET 1
```

**Error: FreeRTOS functions undefined**
```
// Ensure FreeRTOS middleware is added to project
Right-click project → MCUXpresso IDE → Manage SDK Components
→ Select FreeRTOS
```

### Device doesn't boot?

1. Check USB debug cable connected
2. Verify power LED is on
3. Press reset button
4. Check serial console output

### No IP address?

**Symptom:** "Starting DHCP..." but never gets IP

**Solutions:**
1. Check Ethernet cable is connected (LED should blink)
2. Verify DHCP server on network (check router)
3. Try different Ethernet cable
4. Check PHY initialization in code

**Quick test:**
```c
// Try static IP temporarily (in main.c)
IP4_ADDR(&ipaddr, 192, 168, 1, 100);
IP4_ADDR(&netmask, 255, 255, 255, 0);
IP4_ADDR(&gw, 192, 168, 1, 1);
netif_set_addr(&netif, &ipaddr, &netmask, &gw);
```

### Can't access web page?

**Symptom:** Browser shows "Connection refused" or timeout

**Solutions:**
1. Ping the device: `ping 192.168.1.100`
   - If fails: Network issue, check cables/IP
   - If succeeds: Continue below
2. Check firewall (temporarily disable)
3. Try different browser
4. Verify WebServer task is running (check serial debug)

**Debug commands:**
```bash
# Test connectivity
ping 192.168.1.100

# Test port 80 (on Linux/Mac)
telnet 192.168.1.100 80

# Check browser console (F12)
# Look for error messages
```

### WebSocket won't connect?

**Symptom:** Click "Connect" but stays disconnected

**Solutions:**
1. Ensure you logged in first (refresh page if needed)
2. Check browser console (F12) for errors
3. Common issues:
   - Mixed content (HTTP page, HTTPS browser settings)
   - Browser WebSocket blocked by extension
   - Corporate firewall blocking WebSocket

**Browser Console Check:**
```javascript
// Should see in console:
Connecting to ws://192.168.1.100/ws...
>>> Connected to WebSocket server
```

**If you see SHA-1 error:**
```
The WebSocket handshake requires proper SHA-1 implementation.
See WEBSERVER_README.md section "Important: SHA-1 Implementation"
```

## Next Steps

### Customize Credentials
Edit `auth.c`:
```c
#define DEFAULT_USERNAME "your_username"
#define DEFAULT_PASSWORD "your_password"
```
Rebuild and reflash.

### Customize Web Pages
1. Edit `index.html` or `main.html`
2. Run: `python3 generate_web_content.py`
3. Rebuild project

### Send Data from Device
Add to your application task:
```c
void my_task(void *pvParameters) {
    while(1) {
        vTaskDelay(pdMS_TO_TICKS(1000));

        if (webserver_ws_is_connected()) {
            char msg[64];
            snprintf(msg, sizeof(msg), "Sensor: %d", read_sensor());
            webserver_ws_send((uint8_t*)msg, strlen(msg), false);
        }
    }
}
```

### Add HTTPS/WSS
See WEBSERVER_README.md section "Security Considerations"
1. Add mbedTLS to project
2. Enable `USE_MBEDTLS` in webserver.c
3. Configure TLS certificates

## Performance Tips

### Optimize for Speed
```c
// In webserver_config.h:
#define WEBSERVER_BUFFER_SIZE 4096  // Increase buffer
#define WEBSOCKET_MAX_FRAME_SIZE 8192  // Larger frames

// In FreeRTOSConfig.h:
#define configCPU_CLOCK_HZ (600000000UL)  // Max speed
```

### Optimize for Memory
```c
// In webserver_config.h:
#define WEBSERVER_BUFFER_SIZE 1024  // Smaller buffer
#define WEBSERVER_TASK_STACK_SIZE 2048  // Smaller stack
```

### Enable Debug Output
```c
// In webserver_config.h:
#define WEBSERVER_DEBUG 1

// You'll see in serial console:
[WebServer] Client connected from 192.168.1.50
[WebServer] HTTP GET /index.html
[WebServer] WebSocket handshake successful
```

## Common Tasks

### Change Server Port
```c
// In webserver_config.h:
#define WEBSERVER_PORT 8080  // Use port 8080
// Access at: http://192.168.1.100:8080
```

### Increase Session Timeout
```c
// In webserver_config.h:
#define SESSION_TIMEOUT_SEC 7200  // 2 hours
```

### Add Custom WebSocket Handler
```c
// In webserver.c, modify websocket_handle_frame():
case WS_FRAME_TEXT:
    // Your custom processing
    if (strncmp(frame.payload, "CMD:", 4) == 0) {
        handle_command(frame.payload + 4);
    }
    break;
```

## Getting Help

1. Check **WEBSERVER_README.md** for detailed docs
2. Review **CHANGELOG.md** for version info
3. See **example_main.c** for integration examples
4. Enable debug output for diagnostics

## Success Checklist

- [ ] Board powered and connected
- [ ] Python script generated web_content.h
- [ ] Project builds without errors
- [ ] Device gets IP via DHCP
- [ ] Login page loads in browser
- [ ] Authentication works
- [ ] WebSocket connects successfully
- [ ] Messages echo correctly
- [ ] No memory errors in console

**Congratulations! Your embedded WebServer is running!** 🎉

---

*Average setup time: 15 minutes*
*Tested on: i.MX RT1050 EVK*
*Version: 1.0.0*
