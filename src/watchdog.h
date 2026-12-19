#ifndef __WATCHDOG_H__
#define __WATCHDOG_H__

//--------------------------------------------------------
// Restarts the MCU after a crash or a hang, instead of staying frozen.
//
// - Hard fault: HardFault_Handler() sends the traces not sent yet and the
//   address of the crash to Serial1, if it is the debug port, and resets.
// - Hang: a timer interrupt resets when the loop or the Bluefruit
//   callback task has been stuck for too long.
//
// The WDT peripheral is not used: once started it cannot be stopped and
// it survives a soft reset, so it would also reset the bootloader in the
// middle of a firmware update.
//
// Not covered: a fault inside the SoftDevice, and code stuck with the
// interrupts disabled.
//--------------------------------------------------------

// Traces a CPU lockup (crash inside the crash handler), if it is what
// caused the last reset.
void watchdog_report(void);

// Starts monitoring, at the end of setup().
void watchdog_begin(void);

// To be called from loop().
void watchdog_task(void);

#endif
