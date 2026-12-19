#ifndef __CONFIG_H__
#define __CONFIG_H__

//--------------------------------------------------------
// Build time configuration
//
// The options are set here. An option can still be overridden from
// build_flags (-D<OPTION>=<value>), e.g. for a one-off build.
//--------------------------------------------------------


// Serial command line interface on the USB CDC port (Serial).
//   0: disabled, Serial is left free (e.g. for debug traces)
//   1: enabled (default)
#ifndef APP_CLI_ENABLED
#define APP_CLI_ENABLED 1
#endif


// Debug traces of the CLI: commands received, input ignored.
//   0: no (default)
//   1: yes, on the port selected by APP_DEBUG_PORT
#ifndef APP_CLI_TRACE
#define APP_CLI_TRACE 0
#endif


// USB CDC serial port (Serial).
//   1: declared (default), needed by the CLI and by APP_DEBUG_PORT=1
//   0: not declared, the USB device only exposes the Speed Editor
//      interfaces and the keyboard (closer to the original device)
#ifndef APP_USB_CDC_ENABLED
#define APP_USB_CDC_ENABLED 1
#endif


// Debug traces output port (DBG_xxx macros, see debug.h).
#define DEBUG_PORT_NONE     0   // no traces
#define DEBUG_PORT_SERIAL   1   // USB CDC Serial, needs APP_USB_CDC_ENABLED=1
                                // and APP_CLI_ENABLED=0
#define DEBUG_PORT_SERIAL1  2   // hardware UART Serial1 (default)
#ifndef APP_DEBUG_PORT
#define APP_DEBUG_PORT DEBUG_PORT_SERIAL1
#endif


// Polling interval of the Speed Editor HID interface (ms), seen by the
// host in the endpoint descriptor. It bounds how often key reports sent
// to Resolve and jog reports go out.
//   10: same as the Speed Editor's own USB interface (default): Resolve
//       sees the device it knows; jog reports that arrive faster are
//       merged (see task_running()), none is lost
//   1..9: lower latency (about interval/2 on average) for the keys sent
//       to Resolve and the jog
#ifndef CFG_SE_POLL_INTERVAL
#define CFG_SE_POLL_INTERVAL 10
#endif


#if !APP_USB_CDC_ENABLED && APP_CLI_ENABLED
#error "APP_CLI_ENABLED=1 needs APP_USB_CDC_ENABLED=1: the CLI runs on the USB serial port"
#endif
#if !APP_USB_CDC_ENABLED && (APP_DEBUG_PORT == DEBUG_PORT_SERIAL)
#error "APP_DEBUG_PORT=DEBUG_PORT_SERIAL needs APP_USB_CDC_ENABLED=1"
#endif


#endif
