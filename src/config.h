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
// RAM buffer of the traces waiting to be sent (bytes): the code that writes
// a trace does not wait. 16 KB is about 1.4 s of output on Serial1. When it
// is full, the oldest traces are dropped.
#ifndef APP_DEBUG_BUFFER_SIZE
#define APP_DEBUG_BUFFER_SIZE (16*1024)
#endif


// Level of the debug traces, for each module; each level includes the
// lower ones. The traces above it are not compiled in. The parts of
// a module ([BLE][SED], [APP][MAP]...) follow its level.
#define DEBUG_LEVEL_OFF     0   // no traces
#define DEBUG_LEVEL_ERROR   1   // failures, what is dropped
#define DEBUG_LEVEL_INFO    2   // main steps: connection, USB, config
#define DEBUG_LEVEL_DEBUG   3   // details: discovery, requests, keys, jog, mappings, LEDs, CLI commands
#define DEBUG_LEVEL_TRACE   4   // content of every report, every LED write, bond key (BLE)

// Bluetooth side: connection, discovery, authentication, notifications
// ([BLE], [BLE][SED], [BLE][HID], [BLE][DIS])
#ifndef APP_DEBUG_LEVEL_BLE
#define APP_DEBUG_LEVEL_BLE DEBUG_LEVEL_INFO
#endif
// USB side: bus events, reports, vendor and DFU requests
// ([USB], [USB][HID], [USB][DFU], [USB][VND])
#ifndef APP_DEBUG_LEVEL_USB
#define APP_DEBUG_LEVEL_USB DEBUG_LEVEL_INFO
#endif
// Application: boot, config and its storage, remapping engine, LEDs
// ([APP], [APP][CFG], [APP][MAP], [APP][LED])
#ifndef APP_DEBUG_LEVEL_APP
#define APP_DEBUG_LEVEL_APP DEBUG_LEVEL_INFO
#endif
// Command line interface: ignored input, commands (level 3) ([CLI])
#ifndef APP_DEBUG_LEVEL_CLI
#define APP_DEBUG_LEVEL_CLI DEBUG_LEVEL_OFF
#endif

#if (APP_DEBUG_LEVEL_BLE < DEBUG_LEVEL_OFF) || (APP_DEBUG_LEVEL_BLE > DEBUG_LEVEL_TRACE)
#error "Invalid APP_DEBUG_LEVEL_BLE value (0..4)"
#endif
#if (APP_DEBUG_LEVEL_USB < DEBUG_LEVEL_OFF) || (APP_DEBUG_LEVEL_USB > DEBUG_LEVEL_TRACE)
#error "Invalid APP_DEBUG_LEVEL_USB value (0..4)"
#endif
#if (APP_DEBUG_LEVEL_APP < DEBUG_LEVEL_OFF) || (APP_DEBUG_LEVEL_APP > DEBUG_LEVEL_TRACE)
#error "Invalid APP_DEBUG_LEVEL_APP value (0..4)"
#endif
#if (APP_DEBUG_LEVEL_CLI < DEBUG_LEVEL_OFF) || (APP_DEBUG_LEVEL_CLI > DEBUG_LEVEL_TRACE)
#error "Invalid APP_DEBUG_LEVEL_CLI value (0..4)"
#endif
// Everything off: the debug port is not used at all.
#if !APP_DEBUG_LEVEL_BLE && !APP_DEBUG_LEVEL_USB && !APP_DEBUG_LEVEL_APP && !APP_DEBUG_LEVEL_CLI
#undef  APP_DEBUG_PORT
#define APP_DEBUG_PORT DEBUG_PORT_NONE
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


// Firmware version and build of the Speed Editor reported to the host, in
// the feature report 1 and, for the build, as "BuildId" on the vendor
// interface. The Speed Editor itself is not changed.
//   0: those of the Speed Editor (default)
//   APP_SED_FW_VERSION: 0xMMmmrr, e.g. 0x010502 for 1.5.2
//   APP_SED_FW_BUILD:   e.g. 0x7b25024d
#ifndef APP_SED_FW_VERSION
#define APP_SED_FW_VERSION 0
#endif
#ifndef APP_SED_FW_BUILD
#define APP_SED_FW_BUILD 0
#endif


#if !APP_USB_CDC_ENABLED && APP_CLI_ENABLED
#error "APP_CLI_ENABLED=1 needs APP_USB_CDC_ENABLED=1: the CLI runs on the USB serial port"
#endif
#if !APP_USB_CDC_ENABLED && (APP_DEBUG_PORT == DEBUG_PORT_SERIAL)
#error "APP_DEBUG_PORT=DEBUG_PORT_SERIAL needs APP_USB_CDC_ENABLED=1"
#endif


#endif
