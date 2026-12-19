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
static void print_stats(P& out, const char* prefix, const char* eol)
{
  const runtime_stats_t& s = g_stats;
  out.printf("%sBLE interval: %u.%02u ms, slave latency %u, timeout %u ms (%u request%s)%s", prefix,
             (s.ble_interval * 125) / 100, (s.ble_interval * 125) % 100, s.ble_slave_latency,
             s.ble_sup_timeout * 10, s.ble_interval_requests, s.ble_interval_requests == 1 ? "" : "s", eol);
  out.printf("%sBLE reconnections: %lu%s", prefix, (unsigned long) s.ble_reconnections, eol);
  if(s.latency_count)
  {
    out.printf("%sKey latency (BLE -> USB): min %lu us, avg %lu us, max %lu us, %lu reports%s", prefix,
               (unsigned long) s.latency_min_us, (unsigned long) (s.latency_sum_us / s.latency_count),
               (unsigned long) s.latency_max_us, (unsigned long) s.latency_count, eol);
  }
  else
  {
    out.printf("%sKey latency (BLE -> USB): no key report yet%s", prefix, eol);
  }
  out.printf("%sForwarded reports (jog...): %lu sent, %lu delayed (endpoint busy), %lu jog merged, %lu dropped%s", prefix,
             (unsigned long) s.fwd_sent, (unsigned long) s.fwd_retries, (unsigned long) s.fwd_merged,
             (unsigned long) s.fwd_dropped, eol);
  out.printf("%sLED writes: %lu (%s), %lu failed%s", prefix,
             (unsigned long) s.led_writes, s.led_write_no_response ? "without response" : "with response",
             (unsigned long) s.led_write_failures, eol);
  out.printf("%sResolve set reports: %lu queued, %lu written, %lu dropped%s", prefix,
             (unsigned long) s.set_report_queued, (unsigned long) s.set_report_written,
             (unsigned long) s.set_report_dropped, eol);
}

void stats_print(Print* out)
{
  print_stats(*out, "", "\r\n");
}

#if APP_DEBUG_PORT != DEBUG_PORT_NONE
static uint32_t log_period = STATS_LOG_PERIOD_S;      // seconds, 0: off
static uint32_t last_log = 0;
static runtime_stats_t logged;
#endif

void stats_log(uint32_t now)
{
#if APP_DEBUG_PORT != DEBUG_PORT_NONE
  if(log_period == 0 || now - last_log < log_period * 1000) return;
  last_log = now;
  if(memcmp(&logged, &g_stats, sizeof(logged)) == 0) return;
  logged = g_stats;
  DBG_SERIAL.printf("[STATS] ---\n");
  print_stats(DBG_SERIAL, "[STATS] ", "\n");
#else
  (void) now;
#endif
}

#if APP_CLI_ENABLED
static void stats_usage(Print* out)
{
  out->printf("Usage:\r\n");
  out->printf("  stats         show the measurements\r\n");
  out->printf("  stats <s>     also print them in the debug traces at this interval, in\r\n");
  out->printf("                seconds (1..%u), when they changed; off at reboot\r\n", STATS_LOG_PERIOD_MAX_S);
  out->printf("  stats off     stop it\r\n");
  out->printf("  stats reset   reset the counters\r\n");
}

static void print_trace_state(Print* out)
{
#if APP_DEBUG_PORT != DEBUG_PORT_NONE
  if(log_period) out->printf("Trace: %lu s\r\n", (unsigned long) log_period);
  else           out->printf("Trace: off\r\n");
#else
  out->printf("Trace: not available (no debug port in this build)\r\n");
#endif
}

static int cmd_stats(int argc, char* argv[], Print* out)
{
  if(argc < 2)
  {
    stats_print(out);
    print_trace_state(out);
    return 0;
  }
  if(argc > 2)
  {
    out->printf("Too many arguments (stats help)\r\n");
    return 1;
  }
  const char* arg = argv[1];
  if(strcmp(arg, "help") == 0)
  {
    stats_usage(out);
    return 0;
  }
  if(strcmp(arg, "reset") == 0)
  {
    stats_reset();
    out->printf("Counters reset\r\n");
    return 0;
  }

  uint32_t period = 0;
  if(strcmp(arg, "off") != 0)
  {
    char* end = nullptr;
    period = strtoul(arg, &end, 10);
    if(*arg < '0' || *arg > '9' || *end || period < 1 || period > STATS_LOG_PERIOD_MAX_S)
    {
      out->printf("Expected off, reset or an interval in seconds (1..%u), got '%s' (stats help)\r\n",
                  STATS_LOG_PERIOD_MAX_S, arg);
      return 1;
    }
  }
#if APP_DEBUG_PORT != DEBUG_PORT_NONE
  log_period = period;
  last_log = millis();
  memset(&logged, 0, sizeof(logged));      // printed the first time, changed or not
#endif
  print_trace_state(out);
  return 0;
}

void stats_cli_register(CliCommands& commands)
{
  commands.add("stats", "Runtime measurements: stats | <s> | off | reset (stats help)", cmd_stats);
}
#endif
