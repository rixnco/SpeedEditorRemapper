#include <Arduino.h>
#include "config_cli.h"
#include "remap_config.h"

// The CLI has its own channel: a "cfg" command never changes the
// answer the USB host will read, and the other way round.
static config_channel_t cli_config_channel = CONFIG_CHANNEL_INIT;

static void print_hex(Print* out, const uint8_t* data, uint16_t len)
{
  for(uint16_t t=0; t<len; ++t) out->printf("%02x", data[t]);
}

static int hex_digit(char c)
{
  if(c>='0' && c<='9') return c-'0';
  if(c>='a' && c<='f') return c-'a'+10;
  if(c>='A' && c<='F') return c-'A'+10;
  return -1;
}

static void cfg_usage(Print* out)
{
  out->printf("Usage:\r\n");
  out->printf("  cfg <hex>   send a 32-byte config packet and print the answer\r\n");
  out->printf("              64 hex digits: version command data[26] crc32\r\n");
  out->printf("              56 hex digits: same without the crc32 (computed)\r\n");
  out->printf("              spaces between digits are allowed\r\n");
  out->printf("              e.g. GET_CONFIG: cfg 0103 + 52 zeros\r\n");
  out->printf("  cfg show    list the mappings\r\n");
  out->printf("  cfg defaults  reload the built-in config (CAM1..9 -> Alt+1..9 on the base layer)\r\n");
  out->printf("  cfg save    save the config to flash (%s), loaded at boot\r\n", CONFIG_FILE);
  out->printf("  cfg erase   remove the saved config: built-in config at next boot\r\n");
}

// "base,1,3": the base layer, then layers 1..9.
static void layers_to_text(uint16_t mask, char* text, size_t size)
{
  size_t pos = 0;
  text[0] = 0;
  for(int l=0; l<CONFIG_NLAYERS; ++l)
  {
    if(!(mask & (1<<l))) continue;
    int n = (l == 0) ? snprintf(text+pos, size-pos, "base")
                     : snprintf(text+pos, size-pos, pos ? ",%d" : "%d", l);
    if(n<0 || (size_t)n >= size-pos) break;
    pos += n;
  }
  if(pos==0) snprintf(text, size, "none");
}

static void flags_to_text(uint8_t flags, char* text, size_t size)
{
  snprintf(text, size, "%s%s%s%s%s",
           (flags & CONFIG_MAPPING_FLAG_STICKY) ? "sticky " : "",
           (flags & CONFIG_MAPPING_FLAG_TAP)    ? "tap "    : "",
           (flags & CONFIG_MAPPING_FLAG_HOLD)   ? "hold "   : "",
           (flags & CONFIG_MAPPING_FLAG_DOUBLE_TAP) ? "double_tap " : "",
           (flags & ~(CONFIG_MAPPING_FLAG_STICKY|CONFIG_MAPPING_FLAG_TAP|CONFIG_MAPPING_FLAG_HOLD|CONFIG_MAPPING_FLAG_DOUBLE_TAP)) ? "other " : "");
  size_t len = strlen(text);
  if(len) text[len-1] = 0;      // trailing space
  else snprintf(text, size, "-");
}

static int cfg_show(Print* out)
{
  uint16_t count = config_mapping_count();
  config_settings_t s;
  config_get_settings(&s);
  out->printf("Config version %d, %u/%u mappings, %s\r\n",
              CONFIG_VERSION, count, CONFIG_MAX_MAPPINGS,
              config_suspended() ? "SUSPENDED" : "active");
  char passthrough[2*CONFIG_NLAYERS+4];
  char jog_passthrough[2*CONFIG_NLAYERS+4];
  layers_to_text(s.unmapped_passthrough_layer_mask, passthrough, sizeof(passthrough));
  layers_to_text(s.unmapped_jog_passthrough_layer_mask, jog_passthrough, sizeof(jog_passthrough));
  out->printf("  passthrough layers %s, jog %s, tap/hold %lu us, double tap %lu us, macro step +%u ms, flags 0x%02X%s%s\r\n",
              passthrough, jog_passthrough,
              (unsigned long) s.tap_hold_threshold,
              (unsigned long) s.double_tap_window,
              s.macro_entry_duration,
              s.flags,
              (s.flags & CONFIG_FLAG_CAM_LED_BLINK) ? " (CAM LED blink)" : "",
              (s.flags & CONFIG_FLAG_EXCLUSIVE_STICKY_LAYERS) ? " (exclusive sticky layers)" : "");
  if(count) out->printf("  #    source      target      layers                 scaling  flags            hub_ports\r\n");
  for(uint16_t t=0; t<count; ++t)
  {
    mapping_config11_t m;
    if(!config_get_mapping(t, &m)) break;   // cleared meanwhile
    char layers[2*CONFIG_NLAYERS+4];
    char flags[48];
    layers_to_text(m.layer_mask, layers, sizeof(layers));
    flags_to_text(m.flags, flags, sizeof(flags));
    out->printf("  %-4u 0x%08lX  0x%08lX  %-22s %7ld  %-16s 0x%02X\r\n",
                t,
                (unsigned long) m.source_usage,
                (unsigned long) m.target_usage,
                layers,
                (long) m.scaling,
                flags,
                m.hub_ports);
  }

  // Macros: steps in brackets, usages in hex.
  for(uint8_t n=0; n<CONFIG_NMACROS; ++n)
  {
    config_macro_t mac;
    if(!config_get_macro(n, &mac) || !mac.started) continue;
    out->printf("  macro %u (0x%08lX): [", n+1, (unsigned long)(USAGE_PAGE_MACRO | (n+1)));
    bool first = true;
    for(uint8_t t=0; t<mac.len; ++t)
    {
      if(mac.items[t]==0) { out->printf("] ["); first = true; continue; }
      out->printf(first ? "%08lX" : " %08lX", (unsigned long) mac.items[t]);
      first = false;
    }
    out->printf("]\r\n");
  }
  return 0;
}

static int cfg_packet(int argc, char* argv[], Print* out)
{
  uint8_t packet[CONFIG_SIZE];
  uint16_t ndigits = 0;

  // Hex digits may be split over several words.
  for(int a=1; a<argc; ++a)
  {
    for(const char* p=argv[a]; *p; ++p)
    {
      int d = hex_digit(*p);
      if(d<0)
      {
        out->printf("Invalid hex digit '%c'\r\n", *p);
        return 1;
      }
      if(ndigits >= 2*CONFIG_SIZE)
      {
        out->printf("Too many hex digits (max %d)\r\n", 2*CONFIG_SIZE);
        return 1;
      }
      if(ndigits & 1) packet[ndigits/2] |= d;
      else            packet[ndigits/2]  = d<<4;
      ++ndigits;
    }
  }

  if(ndigits == 2*(CONFIG_SIZE-4))
  {
    uint32_t crc = config_crc32(packet, CONFIG_SIZE-4);
    memcpy(&packet[CONFIG_SIZE-4], &crc, sizeof(crc));
  }
  else if(ndigits != 2*CONFIG_SIZE)
  {
    out->printf("Expected %d (or %d) hex digits, got %u\r\n", 2*CONFIG_SIZE, 2*(CONFIG_SIZE-4), ndigits);
    return 1;
  }

  out->printf("> ");
  print_hex(out, packet, CONFIG_SIZE);
  out->printf("\r\n");

  // Same sequence as a host: SET_REPORT then GET_REPORT.
  config_handle_set(&cli_config_channel, packet, CONFIG_SIZE);
  config_task();     // PERSIST_CONFIG: write now, so the read has the result

  uint8_t answer[CONFIG_SIZE];
  bool invalid = (cli_config_channel.last_command == ConfigCommand::INVALID_COMMAND);
  uint16_t len = config_handle_get(&cli_config_channel, answer, sizeof(answer));
  if(len==0)
  {
    out->printf("< (no answer: a USB read would be STALLed)\r\n");
    return 0;
  }
  out->printf("< ");
  print_hex(out, answer, len);
  out->printf(invalid ? "  (INVALID_COMMAND)\r\n" : "\r\n");
  return 0;
}

static int cmd_cfg(int argc, char* argv[], Print* out)
{
  if(argc < 2 || strcmp(argv[1], "help")==0)
  {
    cfg_usage(out);
    return argc < 2 ? 1 : 0;
  }
  if(strcmp(argv[1], "show")==0)
  {
    return cfg_show(out);
  }
  if(strcmp(argv[1], "save")==0)
  {
    PersistConfigReturnCode r = config_persist();
    out->printf("%s\r\n", r == PersistConfigReturnCode::SUCCESS        ? "Saved to " CONFIG_FILE :
                          r == PersistConfigReturnCode::CONFIG_TOO_BIG ? "Config too big" :
                                                                         "Write error");
    return r == PersistConfigReturnCode::SUCCESS ? 0 : 1;
  }
  if(strcmp(argv[1], "erase")==0)
  {
    bool ok = config_erase();
    out->printf(ok ? "Erased: built-in config at next boot ('cfg defaults' to use it now)\r\n"
                   : "Erase failed\r\n");
    return ok ? 0 : 1;
  }
  if(strcmp(argv[1], "defaults")==0)
  {
    config_load_defaults();
    return cfg_show(out);
  }
  return cfg_packet(argc, argv, out);
}

void config_cli_register(CliCommands& commands)
{
  commands.add("cfg", "Remapping config: cfg <hex packet> | show | defaults | save | erase", cmd_cfg);
}
