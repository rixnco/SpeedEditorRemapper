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
// a tag, then the arguments of printf(). The tag is a module or one of its
// parts, <module>_<part>, listed below, which follow the level of the module:
//   DBG_INFO(BLE, "Connected\n");            -> "[BLE] Connected"
//   DBG_INFO(BLE_HID, "Found\n");            -> "[BLE][HID] Found"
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

// Tag of a trace: its prefix, and the level of the module it belongs to.
#define DBG_PREFIX_BLE            "[BLE] "
#define DBG_PREFIX_USB            "[USB] "
#define DBG_PREFIX_APP            "[APP] "
#define DBG_PREFIX_CLI            "[CLI] "

#define DBG_PREFIX_BLE_SED        "[BLE][SED] "   // Speed Editor: authentication, battery
#define APP_DEBUG_LEVEL_BLE_SED   APP_DEBUG_LEVEL_BLE
#define DBG_PREFIX_BLE_HID        "[BLE][HID] "   // HID service of the Speed Editor
#define APP_DEBUG_LEVEL_BLE_HID   APP_DEBUG_LEVEL_BLE
#define DBG_PREFIX_BLE_DIS        "[BLE][DIS] "   // Device Information Service
#define APP_DEBUG_LEVEL_BLE_DIS   APP_DEBUG_LEVEL_BLE

#define DBG_PREFIX_USB_HID        "[USB][HID] "   // reports exchanged with the host
#define APP_DEBUG_LEVEL_USB_HID   APP_DEBUG_LEVEL_USB
#define DBG_PREFIX_USB_DFU        "[USB][DFU] "   // DFU requests from the host
#define APP_DEBUG_LEVEL_USB_DFU   APP_DEBUG_LEVEL_USB
#define DBG_PREFIX_USB_VND        "[USB][VND] "   // vendor requests and data from the host
#define APP_DEBUG_LEVEL_USB_VND   APP_DEBUG_LEVEL_USB

#define DBG_PREFIX_APP_CFG        "[APP][CFG] "   // config: protocol, storage
#define APP_DEBUG_LEVEL_APP_CFG   APP_DEBUG_LEVEL_APP
#define DBG_PREFIX_APP_MAP        "[APP][MAP] "   // remapping engine
#define APP_DEBUG_LEVEL_APP_MAP   APP_DEBUG_LEVEL_APP
#define DBG_PREFIX_APP_LED        "[APP][LED] "   // Speed Editor LEDs
#define APP_DEBUG_LEVEL_APP_LED   APP_DEBUG_LEVEL_APP

#define DBG_ERROR(tag, fmt, ...)  do { if(APP_DEBUG_LEVEL_##tag >= DEBUG_LEVEL_ERROR) DBG_PRINTF(DBG_PREFIX_##tag fmt, ##__VA_ARGS__); } while(0)
#define DBG_INFO(tag, fmt, ...)  do { if(APP_DEBUG_LEVEL_##tag >= DEBUG_LEVEL_INFO) DBG_PRINTF(DBG_PREFIX_##tag fmt, ##__VA_ARGS__); } while(0)
#define DBG_DEBUG(tag, fmt, ...)  do { if(APP_DEBUG_LEVEL_##tag >= DEBUG_LEVEL_DEBUG) DBG_PRINTF(DBG_PREFIX_##tag fmt, ##__VA_ARGS__); } while(0)
#define DBG_TRACE(tag, fmt, ...)  do { if(APP_DEBUG_LEVEL_##tag >= DEBUG_LEVEL_TRACE) DBG_PRINTF(DBG_PREFIX_##tag fmt, ##__VA_ARGS__); } while(0)
#define DBG_MORE(level, tag, ...) do { if(APP_DEBUG_LEVEL_##tag >= DEBUG_LEVEL_##level) DBG_PRINTF(__VA_ARGS__); } while(0)

#endif
