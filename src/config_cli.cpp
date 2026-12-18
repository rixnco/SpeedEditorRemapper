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
  out->printf("  cfg show    list the settings, mappings and macros\r\n");
  out->printf("  cfg clear   empty config: no mapping, no macro, default settings\r\n");
  out->printf("              (the saved config is kept)\r\n");
  out->printf("  cfg add <input>,<output>,<layers>,<scaling>,<flags>\r\n");
  out->printf("              append a mapping; the 5 fields are required, empty = default\r\n");
  out->printf("              input, output: hex usages, e.g. 0xFF020033,0x0007041E\r\n");
  out->printf("              layers: 0..9 separated by |, e.g. 0|2 (default 0)\r\n");
  out->printf("              scaling: decimal, e.g. 0.25 (default 1)\r\n");
  out->printf("              flags: s(ticky) t(ap) d(ouble tap) h(old) separated by |,\r\n");
  out->printf("                     e.g. t|h (default none)\r\n");
  out->printf("              e.g. cfg add 0xFF020033,0x0007041E,0,1,t\r\n");
  out->printf("  cfg rm <index>  remove mapping <index> (# in cfg show)\r\n");
  out->printf("  cfg defaults  reload the built-in config (CAM1..9 -> Alt+1..9 on the base layer)\r\n");
  out->printf("  cfg save    save the config to flash (%s), loaded at boot\r\n", CONFIG_FILE);
  out->printf("  cfg erase   remove the saved config: built-in config at next boot\r\n");
  out->printf("Changes are used at once and lost at reboot unless saved (cfg save).\r\n");
}

// "0|1|3": layer 0 (base) to 9, as cfg add takes them; "-" for none.
static void layers_to_text(uint16_t mask, char* text, size_t size)
{
  size_t pos = 0;
  text[0] = 0;
  for(int l=0; l<CONFIG_NLAYERS; ++l)
  {
    if(!(mask & (1<<l))) continue;
    int n = snprintf(text+pos, size-pos, pos ? "|%d" : "%d", l);
    if(n<0 || (size_t)n >= size-pos) break;
    pos += n;
  }
  if(pos==0) snprintf(text, size, "-");
}

// Mapping flags as cfg add takes them: "s|t|d|h" ("?" for an unknown
// bit), "-" for none.
static const struct { uint8_t flag; char letter; } FLAG_LETTERS[] = {
  { CONFIG_MAPPING_FLAG_STICKY, 's' },
  { CONFIG_MAPPING_FLAG_TAP, 't' },
  { CONFIG_MAPPING_FLAG_DOUBLE_TAP, 'd' },
  { CONFIG_MAPPING_FLAG_HOLD, 'h' },
};

static void flags_to_text(uint8_t flags, char* text, size_t size)
{
  size_t pos = 0;
  uint8_t known = 0;
  for(const auto& f : FLAG_LETTERS)
  {
    known |= f.flag;
    if((flags & f.flag) && pos + 2 < size)
    {
      if(pos) text[pos++] = '|';
      text[pos++] = f.letter;
    }
  }
  if((flags & ~known) && pos + 2 < size)
  {
    if(pos) text[pos++] = '|';
    text[pos++] = '?';
  }
  if(pos == 0) text[pos++] = '-';
  text[pos] = 0;
}

// Scaling (x1000) as a decimal: 1000 -> "1", 250 -> "0.25", -500 -> "-0.5".
static void scaling_to_text(int32_t scaling, char* text, size_t size)
{
  uint32_t a = scaling < 0 ? (uint32_t)(-(int64_t)scaling) : (uint32_t)scaling;
  uint32_t frac = a % 1000;
  int n = snprintf(text, size, "%s%lu", scaling < 0 ? "-" : "", (unsigned long)(a / 1000));
  if(frac && n > 0 && (size_t)n < size)
  {
    char digits[5];
    snprintf(digits, sizeof(digits), ".%03lu", (unsigned long) frac);
    for(int t = 3; digits[t] == '0'; --t) digits[t] = 0;     // trailing zeros
    snprintf(text + n, size - n, "%s", digits);
  }
}

// cfg add fields. Each returns false on a syntax error.
static bool parse_usage(const char* s, uint32_t* usage)
{
  if(s[0]=='0' && (s[1]=='x' || s[1]=='X')) s += 2;
  if(!*s || strlen(s) > 8) return false;
  uint32_t v = 0;
  for(; *s; ++s)
  {
    int d = hex_digit(*s);
    if(d < 0) return false;
    v = (v << 4) | d;
  }
  *usage = v;
  return true;
}

static bool parse_layers(const char* s, uint16_t* mask)
{
  if(!*s) { *mask = 1; return true; }              // default: layer 0
  uint16_t m = 0;
  for(;;)
  {
    if(*s < '0' || *s > '9') return false;
    m |= 1 << (*s - '0');
    ++s;
    if(!*s) break;
    if(*s != '|') return false;
    ++s;
  }
  *mask = m;
  return true;
}

// Decimal, up to 3 digits after the point: "0.25" -> 250.
static bool parse_scaling(const char* s, int32_t* scaling)
{
  if(!*s) { *scaling = 1000; return true; }
  bool neg = (*s == '-');
  if(*s == '-' || *s == '+') ++s;
  int64_t v = 0;
  int digits = 0, decimals = -1;
  for(; *s; ++s)
  {
    if(*s == '.' && decimals < 0) { decimals = 0; continue; }
    if(*s < '0' || *s > '9') return false;
    if(decimals >= 0 && ++decimals > 3) return false;
    v = v * 10 + (*s - '0');
    if(v > 2147483647LL) return false;
    ++digits;
  }
  if(!digits) return false;
  for(int t = (decimals < 0 ? 0 : decimals); t < 3; ++t) v *= 10;
  if(v > 2147483647LL) return false;
  *scaling = (int32_t)(neg ? -v : v);
  return true;
}

static bool parse_flags(const char* s, uint8_t* flags)
{
  uint8_t f = 0;
  while(*s)
  {
    uint8_t bit = 0;
    for(const auto& fl : FLAG_LETTERS) if(*s == fl.letter || *s == fl.letter - 32) bit = fl.flag;
    if(!bit) return false;
    f |= bit;
    ++s;
    if(*s == '|') { ++s; if(!*s) return false; }
    else if(*s) return false;
  }
  *flags = f;
  return true;
}

static int cfg_add(int argc, char* argv[], Print* out)
{
  // The fields may be split by spaces: join the words.
  char line[96];
  size_t len = 0;
  for(int a=2; a<argc; ++a)
  {
    size_t l = strlen(argv[a]);
    if(len + l >= sizeof(line)) { out->printf("Line too long\r\n"); return 1; }
    memcpy(line + len, argv[a], l);
    len += l;
  }
  line[len] = 0;

  char* field[5];
  int nfields = 0;
  char* p = line;
  for(;;)
  {
    if(nfields == 5) { nfields++; break; }
    field[nfields++] = p;
    char* comma = strchr(p, ',');
    if(!comma) break;
    *comma = 0;
    p = comma + 1;
  }
  if(nfields != 5)
  {
    out->printf("Expected 5 fields: <input>,<output>,<layers>,<scaling>,<flags> (cfg help)\r\n");
    return 1;
  }

  mapping_config11_t m;
  if(!parse_usage(field[0], &m.source_usage)) { out->printf("Invalid input '%s' (hex usage)\r\n", field[0]); return 1; }
  if(!parse_usage(field[1], &m.target_usage)) { out->printf("Invalid output '%s' (hex usage)\r\n", field[1]); return 1; }
  if(!parse_layers(field[2], &m.layer_mask)) { out->printf("Invalid layers '%s' (0..9 separated by |)\r\n", field[2]); return 1; }
  if(!parse_scaling(field[3], &m.scaling))   { out->printf("Invalid scaling '%s' (decimal, 3 decimals max)\r\n", field[3]); return 1; }
  if(!parse_flags(field[4], &m.flags))       { out->printf("Invalid flags '%s' (s, t, d, h separated by |)\r\n", field[4]); return 1; }
  if(!config_add_mapping(&m))
  {
    out->printf("Mapping table full (%u)\r\n", CONFIG_MAX_MAPPINGS);
    return 1;
  }
  out->printf("Added mapping %u\r\n", config_mapping_count() - 1);
  return 0;
}

static int cfg_rm(int argc, char* argv[], Print* out)
{
  char* end = nullptr;
  unsigned long index = (argc == 3) ? strtoul(argv[2], &end, 10) : 0;
  if(argc != 3 || !argv[2][0] || *end)
  {
    out->printf("Usage: cfg rm <index>\r\n");
    return 1;
  }
  if(index > 0xFFFF || !config_remove_mapping((uint16_t) index))
  {
    out->printf("No mapping %lu (%u mappings)\r\n", index, config_mapping_count());
    return 1;
  }
  out->printf("Removed mapping %lu\r\n", index);
  return 0;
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
  if(count) out->printf("  #    input       output      layers                scaling  flags\r\n");
  for(uint16_t t=0; t<count; ++t)
  {
    mapping_config11_t m;
    if(!config_get_mapping(t, &m)) break;   // cleared meanwhile
    char layers[2*CONFIG_NLAYERS+4];
    char flags[16];
    char scaling[16];
    layers_to_text(m.layer_mask, layers, sizeof(layers));
    flags_to_text(m.flags, flags, sizeof(flags));
    scaling_to_text(m.scaling, scaling, sizeof(scaling));
    out->printf("  %-4u 0x%08lX  0x%08lX  %-20s %8s  %s\r\n",
                t,
                (unsigned long) m.source_usage,
                (unsigned long) m.target_usage,
                layers,
                scaling,
                flags);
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
  if(strcmp(argv[1], "clear")==0)
  {
    config_clear();
    out->printf("Config cleared: no mapping, no macro, default settings (saved config unchanged)\r\n");
    return 0;
  }
  if(strcmp(argv[1], "add")==0)
  {
    return cfg_add(argc, argv, out);
  }
  if(strcmp(argv[1], "rm")==0)
  {
    return cfg_rm(argc, argv, out);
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
  commands.add("cfg", "Remapping config: cfg <hex packet> | show | clear | add | rm | defaults | save | erase", cmd_cfg);
}
