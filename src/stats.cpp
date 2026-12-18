#include "config.h"
#include "stats.h"
#include "debug.h"

runtime_stats_t g_stats;

void stats_reset(void)
{
  uint16_t interval = g_stats.ble_interval;
  uint16_t latency = g_stats.ble_slave_latency;
  uint16_t timeout = g_stats.ble_sup_timeout;
  uint8_t  requests = g_stats.ble_interval_requests;
  bool     no_resp = g_stats.led_write_no_response;
  memset(&g_stats, 0, sizeof(g_stats));
  g_stats.ble_interval = interval;              // connection state, not counters
  g_stats.ble_slave_latency = latency;
  g_stats.ble_sup_timeout = timeout;
  g_stats.ble_interval_requests = requests;
  g_stats.led_write_no_response = no_resp;
}

void stats_latency(uint32_t us)
{
  if(g_stats.latency_count == 0 || us < g_stats.latency_min_us) g_stats.latency_min_us = us;
  if(us > g_stats.latency_max_us) g_stats.latency_max_us = us;
  g_stats.latency_sum_us += us;
  g_stats.latency_count++;
}

// Prints to a Print (CLI) or to the debug traces.
template<typename P>
static void print_stats(P& out, const char* eol)
{
  const runtime_stats_t& s = g_stats;
  out.printf("BLE interval: %u.%02u ms, slave latency %u, timeout %u ms (%u request%s)%s",
             (s.ble_interval * 125) / 100, (s.ble_interval * 125) % 100, s.ble_slave_latency,
             s.ble_sup_timeout * 10, s.ble_interval_requests, s.ble_interval_requests == 1 ? "" : "s", eol);
  if(s.latency_count)
  {
    out.printf("Key latency (BLE -> USB): min %lu us, avg %lu us, max %lu us, %lu reports%s",
               (unsigned long) s.latency_min_us, (unsigned long) (s.latency_sum_us / s.latency_count),
               (unsigned long) s.latency_max_us, (unsigned long) s.latency_count, eol);
  }
  else
  {
    out.printf("Key latency (BLE -> USB): no key report yet%s", eol);
  }
  out.printf("Forwarded reports (jog...): %lu sent, %lu delayed (endpoint busy), %lu jog merged, %lu dropped%s",
             (unsigned long) s.fwd_sent, (unsigned long) s.fwd_retries, (unsigned long) s.fwd_merged,
             (unsigned long) s.fwd_dropped, eol);
  out.printf("LED writes: %lu (%s), %lu failed%s",
             (unsigned long) s.led_writes, s.led_write_no_response ? "without response" : "with response",
             (unsigned long) s.led_write_failures, eol);
  out.printf("Resolve set reports: %lu queued, %lu written, %lu dropped%s",
             (unsigned long) s.set_report_queued, (unsigned long) s.set_report_written,
             (unsigned long) s.set_report_dropped, eol);
}

void stats_print(Print* out)
{
  print_stats(*out, "\r\n");
}

void stats_log(uint32_t now)
{
#if APP_DEBUG_PORT != DEBUG_PORT_NONE
  static uint32_t last_log = 0;
  static runtime_stats_t logged;
  if(now - last_log < STATS_LOG_PERIOD_MS) return;
  last_log = now;
  if(memcmp(&logged, &g_stats, sizeof(logged)) == 0) return;
  logged = g_stats;
  DBG_SERIAL.printf("[STATS] ---\n");
  print_stats(DBG_SERIAL, "\n");
#else
  (void) now;
#endif
}

#if APP_CLI_ENABLED
static int cmd_stats(int argc, char* argv[], Print* out)
{
  if(argc > 1 && strcmp(argv[1], "reset") == 0)
  {
    stats_reset();
    out->printf("Counters reset\r\n");
    return 0;
  }
  if(argc > 1)
  {
    out->printf("Usage: stats [reset]\r\n");
    return 1;
  }
  stats_print(out);
  return 0;
}

void stats_cli_register(CliCommands& commands)
{
  commands.add("stats", "runtime measurements: BLE interval, key latency, forwarded reports, LEDs (stats reset)", cmd_stats);
}
#endif
