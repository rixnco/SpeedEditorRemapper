#ifndef __STATS_H__
#define __STATS_H__

//--------------------------------------------------------
// Runtime measurements, shown by the "stats" CLI command and in the
// debug traces (stats_log(), off by default: "stats <s>" turns it on). Counters are only written from the loop task, except
// where noted; reading them from the CLI (same task) needs no lock.
//--------------------------------------------------------

#include <Arduino.h>

// Period of the stats in the debug traces at boot, in seconds, 0: off.
#ifndef STATS_LOG_PERIOD_S
#define STATS_LOG_PERIOD_S  0
#endif
// Longest period for "stats <s>".
#define STATS_LOG_PERIOD_MAX_S  3600

typedef struct {
  // BLE connection with the Speed Editor (units of 1.25 ms / 10 ms).
  uint16_t ble_interval;
  uint16_t ble_slave_latency;
  uint16_t ble_sup_timeout;
  uint8_t  ble_interval_requests;    // connection parameter requests sent

  uint32_t ble_reconnections;        // links lost and back since the boot

  // Key report latency: BLE notification received -> first USB report
  // (keyboard or Speed Editor) sent because of it, in microseconds.
  uint32_t latency_count;
  uint32_t latency_min_us;
  uint32_t latency_max_us;
  uint64_t latency_sum_us;

  // Reports forwarded to Resolve as is (jog, battery...).
  uint32_t fwd_sent;
  uint32_t fwd_retries;              // endpoint busy: sent later
  uint32_t fwd_merged;               // jog reports merged into a pending one
  uint32_t fwd_dropped;              // endpoint busy for too long

  // LED writes to the Speed Editor.
  uint32_t led_writes;
  uint32_t led_write_failures;
  bool     led_write_no_response;    // write without response used

  // Resolve's other output / feature reports, written from the loop.
  uint32_t set_report_queued;        // updated from the USB task
  uint32_t set_report_dropped;       // queue full (USB task)
  uint32_t set_report_written;
} runtime_stats_t;

extern runtime_stats_t g_stats;

void stats_reset(void);
void stats_latency(uint32_t us);
void stats_print(Print* out);
// Prints the stats in the debug traces at the chosen period, if they
// changed.
void stats_log(uint32_t now);

#if APP_CLI_ENABLED
#include "CliCommands.h"
void stats_cli_register(CliCommands& commands);
#endif

#endif
