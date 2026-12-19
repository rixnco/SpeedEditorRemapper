#include <Arduino.h>
#include "utility/AdaCallback.h"
#include "debug.h"
#include "watchdog.h"

// Longest time without a sign of life. Both are far above the longest
// normal case: the loop is held about 15 s by a failing authentication,
// the callback task by the discovery of the services on a bad link.
#define LOOP_TIMEOUT_S       30
#define CALLBACK_TIMEOUT_S   60

// TIMER0 belongs to the SoftDevice, TIMER2 holds the bootloader version.
#define WDG_TIMER            NRF_TIMER4
#define WDG_IRQn             TIMER4_IRQn
#define WDG_IRQ_PRIORITY     2          // highest one left by the SoftDevice

static volatile uint32_t loop_stuck_s = 0;
static volatile uint32_t callback_stuck_s = 0;
static volatile bool ping_pending = false;

// Sends a message without interrupts nor RTOS, then resets.
static void die(const char* msg, int len) __attribute__((noreturn));
static void die(const char* msg, int len)
{
  __disable_irq();
#if APP_DEBUG_PORT == DEBUG_PORT_SERIAL1
  if(APP_DEBUG_LEVEL_APP >= DEBUG_LEVEL_ERROR && len > 0 && NRF_UARTE0->ENABLE)
  {
    delayMicroseconds(10000);           // end of the transfer in progress
    NRF_UARTE0->EVENTS_ENDTX = 0;
    NRF_UARTE0->TXD.PTR = (uint32_t)msg;
    NRF_UARTE0->TXD.MAXCNT = len;
    NRF_UARTE0->TASKS_STARTTX = 1;
    for(int t=0; t<3000 && !NRF_UARTE0->EVENTS_ENDTX; ++t) delayMicroseconds(10);
    delayMicroseconds(500);             // last byte
  }
#else
  (void)msg; (void)len;
#endif
  NVIC_SystemReset();
  while(1) {}
}

static char msg[128];      // in RAM: required by the UART's DMA

// frame: registers stacked by the CPU: r0-r3, r12, lr, pc, xpsr
extern "C" __attribute__((used, noreturn)) void hard_fault(const uint32_t* frame)
{
  int len = snprintf(msg, sizeof(msg), "\n[APP] CRASH pc=%08lX lr=%08lX cfsr=%08lX bfar=%08lX - resetting\n",
                     (unsigned long)frame[6], (unsigned long)frame[5],
                     (unsigned long)SCB->CFSR, (unsigned long)SCB->BFAR);
  die(msg, min(len, (int)sizeof(msg)-1));
}

extern "C" __attribute__((naked)) void HardFault_Handler(void)
{
  __asm volatile(
    "tst lr, #4      \n"     // which stack was in use
    "ite eq          \n"
    "mrseq r0, msp   \n"
    "mrsne r0, psp   \n"
    "b hard_fault    \n");
}

// Every second
extern "C" void TIMER4_IRQHandler(void)
{
  WDG_TIMER->EVENTS_COMPARE[0] = 0;
  (void)WDG_TIMER->EVENTS_COMPARE[0];   // make sure it is cleared before leaving

  ++loop_stuck_s;
  if(ping_pending) ++callback_stuck_s;

  const char* who = nullptr;
  if(loop_stuck_s > LOOP_TIMEOUT_S) who = "loop";
  else if(callback_stuck_s > CALLBACK_TIMEOUT_S) who = "BLE callbacks";
  if(who)
  {
    int len = snprintf(msg, sizeof(msg), "\n[APP] HANG: %s stuck - resetting\n", who);
    die(msg, min(len, (int)sizeof(msg)-1));
  }
}

// Runs in the Bluefruit callback task
static void ping(void)
{
  callback_stuck_s = 0;
  ping_pending = false;
}

void watchdog_report(void)
{
  if(readResetReason() & POWER_RESETREAS_LOCKUP_Msk) DBG_ERROR(APP, "Restarted after a CPU lockup\n");
}

void watchdog_begin(void)
{
  loop_stuck_s = 0;
  WDG_TIMER->TASKS_STOP  = 1;
  WDG_TIMER->MODE        = TIMER_MODE_MODE_Timer;
  WDG_TIMER->BITMODE     = TIMER_BITMODE_BITMODE_32Bit;
  WDG_TIMER->PRESCALER   = 9;                        // 16 MHz / 2^9 = 31250 Hz
  WDG_TIMER->CC[0]       = 31250;
  WDG_TIMER->SHORTS      = TIMER_SHORTS_COMPARE0_CLEAR_Msk;
  WDG_TIMER->EVENTS_COMPARE[0] = 0;
  WDG_TIMER->INTENSET    = TIMER_INTENSET_COMPARE0_Msk;
  NVIC_SetPriority(WDG_IRQn, WDG_IRQ_PRIORITY);
  NVIC_ClearPendingIRQ(WDG_IRQn);
  NVIC_EnableIRQ(WDG_IRQn);
  WDG_TIMER->TASKS_CLEAR = 1;
  WDG_TIMER->TASKS_START = 1;
}

void watchdog_task(void)
{
  static uint32_t last_ping_ms = 0;
  loop_stuck_s = 0;
  if(!ping_pending && millis() - last_ping_ms >= 1000)
  {
    last_ping_ms = millis();
    ping_pending = true;
    if(!ada_callback(NULL, 0, ping)) ping_pending = false;      // out of memory
  }
}
