#ifndef __DEBUG_H__
#define __DEBUG_H__

#include <Arduino.h>
#include "config.h"

//--------------------------------------------------------
// Debug traces
//
// The output port is selected with APP_DEBUG_PORT (see config.h):
//   DEBUG_PORT_NONE   (0): traces compiled out
//   DEBUG_PORT_SERIAL (1): USB CDC Serial (requires APP_USB_CDC_ENABLED=1
//                          and APP_CLI_ENABLED=0)
//   DEBUG_PORT_SERIAL1(2): hardware UART Serial1, 115200 baud (default)
//
// Each module (BLE, USB, APP, CLI) has its level, APP_DEBUG_LEVEL_<module>
// in config.h. DBG_ERROR(), DBG_INFO(), DBG_DEBUG() and DBG_TRACE() take
// a prefix, then the arguments of printf(). The prefix is a module or one
// of its parts, listed below, which follow the level of the module:
//   DBG_INFO(BLE, "Connected\n");            -> "[BLE] Connected"
// DBG_MORE(TRACE, BLE, ...) continues a line started with DBG_TRACE(BLE, ...).
//
// DBG_TASK() must be called regularly from loop(): with the USB Serial
// port it sends the buffered traces (see below); otherwise it does nothing.
//--------------------------------------------------------

#if APP_DEBUG_PORT == DEBUG_PORT_SERIAL1

#define DBG_SERIAL        Serial1
#define DBG_INIT()        Serial1.begin(115200)
#define DBG_FLUSH()       Serial1.flush()
#define DBG_TASK()        do {} while(0)

#elif APP_DEBUG_PORT == DEBUG_PORT_SERIAL

#if APP_CLI_ENABLED
#error "APP_DEBUG_PORT=DEBUG_PORT_SERIAL needs APP_CLI_ENABLED=0: the CLI already uses Serial"
#endif
// Traces are not written directly to Serial: they are stored in a RAM
// ring buffer (CFG_DEBUG_BUFFER_SIZE bytes) and sent to Serial from loop()
// by DBG_TASK(). This is required because:
// - many traces are emitted from TinyUSB callbacks, i.e. from the USB
//   task itself: writing to Serial there can block forever once the CDC
//   FIFO is full, since only that same task can empty it;
// - Serial only exists once the device is attached to USB and a terminal
//   has opened the port; earlier traces are kept instead of being lost.
// When the buffer overflows, the oldest traces are dropped and the number
// of lost bytes is reported.
#include <Adafruit_TinyUSB.h>

#ifndef CFG_DEBUG_BUFFER_SIZE
#define CFG_DEBUG_BUFFER_SIZE (16*1024)
#endif

class DebugBuffer : public Print
{
public:
  using Print::write;
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t *buffer, size_t size) override;
  // Send as much buffered data to 'out' as it can take without blocking.
  void drain(Adafruit_USBD_CDC &out);
private:
  uint8_t  _buf[CFG_DEBUG_BUFFER_SIZE];
  volatile uint32_t _head = 0;   // next write position
  volatile uint32_t _tail = 0;   // next read position
  volatile uint32_t _lost = 0;   // bytes dropped on overflow
};
extern DebugBuffer DbgBuffer;

#define DBG_SERIAL        DbgBuffer
#define DBG_INIT()        do {} while(0)
#define DBG_FLUSH()       do {} while(0)
#define DBG_TASK()        DbgBuffer.drain(Serial)

#elif APP_DEBUG_PORT == DEBUG_PORT_NONE

// The arguments are still passed to an empty inline function so that
// variables only used by traces do not trigger "unused variable"
// warnings. The calls are optimised away entirely.
template<typename... Args> static inline void dbg_discard(const Args&...) {}

#define DBG_INIT()        do {} while(0)
#define DBG_PRINT(...)    dbg_discard(__VA_ARGS__)
#define DBG_PRINTLN(...)  dbg_discard(__VA_ARGS__)
#define DBG_PRINTF(...)   dbg_discard(__VA_ARGS__)
#define DBG_FLUSH()       do {} while(0)
#define DBG_TASK()        do {} while(0)

#else
#error "Invalid APP_DEBUG_PORT value"
#endif

#ifdef DBG_SERIAL
#define DBG_PRINT(...)    DBG_SERIAL.print(__VA_ARGS__)
#define DBG_PRINTLN(...)  DBG_SERIAL.println(__VA_ARGS__)
#define DBG_PRINTF(...)   DBG_SERIAL.printf(__VA_ARGS__)
#endif

// Prefixes other than the modules, and the module whose level they follow.
#define APP_DEBUG_LEVEL_SED   APP_DEBUG_LEVEL_BLE   // Speed Editor: authentication, battery
#define APP_DEBUG_LEVEL_HID   APP_DEBUG_LEVEL_BLE   // HID service of the Speed Editor
#define APP_DEBUG_LEVEL_DIS   APP_DEBUG_LEVEL_BLE   // Device Information Service
#define APP_DEBUG_LEVEL_DFU   APP_DEBUG_LEVEL_USB   // DFU requests from the host
#define APP_DEBUG_LEVEL_CFG   APP_DEBUG_LEVEL_APP   // config: protocol, storage
#define APP_DEBUG_LEVEL_MAP   APP_DEBUG_LEVEL_APP   // remapping engine
#define APP_DEBUG_LEVEL_LED   APP_DEBUG_LEVEL_APP   // Speed Editor LEDs

#define DBG_ERROR(mod, fmt, ...)  do { if(APP_DEBUG_LEVEL_##mod >= DEBUG_LEVEL_ERROR) DBG_PRINTF("[" #mod "] " fmt, ##__VA_ARGS__); } while(0)
#define DBG_INFO(mod, fmt, ...)  do { if(APP_DEBUG_LEVEL_##mod >= DEBUG_LEVEL_INFO) DBG_PRINTF("[" #mod "] " fmt, ##__VA_ARGS__); } while(0)
#define DBG_DEBUG(mod, fmt, ...)  do { if(APP_DEBUG_LEVEL_##mod >= DEBUG_LEVEL_DEBUG) DBG_PRINTF("[" #mod "] " fmt, ##__VA_ARGS__); } while(0)
#define DBG_TRACE(mod, fmt, ...)  do { if(APP_DEBUG_LEVEL_##mod >= DEBUG_LEVEL_TRACE) DBG_PRINTF("[" #mod "] " fmt, ##__VA_ARGS__); } while(0)
#define DBG_MORE(level, mod, ...) do { if(APP_DEBUG_LEVEL_##mod >= DEBUG_LEVEL_##level) DBG_PRINTF(__VA_ARGS__); } while(0)

#endif
