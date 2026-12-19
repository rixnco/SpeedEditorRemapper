#include <Arduino.h>
#include "config_cli.h"
#include "remap_config.h"

// The CLI has its own channel: a "raw" command never changes the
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

static bool is_help(int argc, char* argv[])
{
  return argc == 2 && strcmp(argv[1], "help") == 0;
}

static void cfg_usage(Print* out)
{
  out->printf("Usage:\r\n");
  out->printf("  cfg [show]    show the settings, mappings and macros\r\n");
  out->printf("  cfg clear [all|map|macro|set]\r\n");
  out->printf("                clear everything (default), the mappings, the macros, or put\r\n");
  out->printf("                the settings back to their defaults; the saved config is kept\r\n");
  out->printf("  cfg save      save the config to flash (%s), loaded at boot\r\n", CONFIG_FILE);
  out->printf("  cfg load      reload the saved config\r\n");
  out->printf("  cfg defaults  reload the built-in config (CAM1..9 -> Alt+1..9 on layer 0)\r\n");
  out->printf("  cfg erase     remove the saved config: built-in config at next boot\r\n");
  out->printf("See also: map help, macro help, set help, raw help\r\n");
}

static void map_usage(Print* out)
{
  out->printf("Usage:\r\n");
  out->printf("  map                list the mappings\r\n");
  out->printf("  map <index>        show a mapping\r\n");
  out->printf("  map <index> <in> <out> <layers> <scaling> <flags>\r\n");
  out->printf("                     change a mapping; an empty field keeps its value:\r\n");
  out->printf("                     map 3,,,0|2,, only changes the layers\r\n");
  out->printf("  map add <in> <out> <layers> <scaling> <flags>          add at the end\r\n");
  out->printf("  map ins <index> <in> <out> <layers> <scaling> <flags>  insert at <index>\r\n");
  out->printf("                     an empty layers, scaling or flags takes its default\r\n");
  out->printf("  map mv <from> <to> move a mapping to index <to>\r\n");
  out->printf("  map rm <index>     remove a mapping, the next ones move up\r\n");
  out->printf("The 5 fields are always required (an empty one is written with commas):\r\n");
  out->printf("  in, out   hex usages, e.g. 0xFF020033 0x0007041E\r\n");
  out->printf("  layers    0..9 separated by |, - for none (default 0)\r\n");
  out->printf("  scaling   decimal, e.g. 0.25 (default 1)\r\n");
  out->printf("  flags     s(ticky) t(ap) d(ouble tap) h(old) separated by |, - for none\r\n");
  out->printf("            (default none)\r\n");
  out->printf("e.g. map add 0xFF020033 0x0007041E 0 1 t\r\n");
  out->printf("Fields are separated by spaces or commas. Changes are used at once and\r\n");
  out->printf("lost at reboot unless saved (cfg save).\r\n");
}

static void macro_usage(Print* out)
{
  out->printf("Usage:\r\n");
  out->printf("  macro              list the macros\r\n");
  out->printf("  macro <n>          show macro n (1..%u)\r\n", CONFIG_NMACROS);
  out->printf("  macro <n> <step> <step> ...  set macro n\r\n");
  out->printf("  macro rm <n>       clear macro n\r\n");
  out->printf("A step is hex usages pressed together, separated by |; - is an empty step\r\n");
  out->printf("(a pause). %u items max, step separators included.\r\n", CONFIG_MACRO_MAX_ITEMS);
  out->printf("e.g. macro 1 0x00070106 0x00070119  (Ctrl+C then Ctrl+V)\r\n");
  out->printf("A mapping plays macro n with the output 0xFFF200nn (nn: n in hex).\r\n");
  out->printf("Fields are separated by spaces or commas. Changes are used at once and\r\n");
  out->printf("lost at reboot unless saved (cfg save).\r\n");
}

static void set_usage(Print* out)
{
  out->printf("Usage:\r\n");
  out->printf("  set                       show the settings\r\n");
  out->printf("  set <name>=<value> ...    change settings (the others are kept)\r\n");
  out->printf("  key_passthrough, jog_passthrough   layers where unmapped keys / the jog\r\n");
  out->printf("                            wheel go to Resolve: 0..9 separated by |, - for none\r\n");
  out->printf("  tap_hold, double_tap      ms\r\n");
  out->printf("  macro_step                ms per macro step\r\n");
  out->printf("  cam_blink, exclusive (sticky layers)   on / off\r\n");
  out->printf("e.g. set tap_hold=180 double_tap=300 exclusive=off\r\n");
  out->printf("Fields are separated by spaces or commas. Changes are used at once and\r\n");
  out->printf("lost at reboot unless saved (cfg save).\r\n");
}

static void raw_usage(Print* out)
{
  out->printf("Usage:\r\n");
  out->printf("  raw <hex>   send a 32-byte config packet and print the answer\r\n");
  out->printf("              64 hex digits: version command data[26] crc32\r\n");
  out->printf("              56 hex digits: same without the crc32 (computed)\r\n");
  out->printf("              spaces between digits are allowed\r\n");
  out->printf("              e.g. GET_CONFIG: raw 0103 + 52 zeros\r\n");
}

// "0|1|3": layer 0 (base) to 9, as map add takes them; "-" for none.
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

// Mapping flags as map add takes them: "s|t|d|h" ("?" for an unknown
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

// Fields of a mapping. Each returns false on a syntax error.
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
  if(strcmp(s, "-") == 0) { *mask = 0; return true; }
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

// Decimal, up to 3 digits after the point, times 1000: "0.25" -> 250.
static bool parse_milli(const char* s, int32_t* value)
{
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
  *value = (int32_t)(neg ? -v : v);
  return true;
}

static bool parse_scaling(const char* s, int32_t* scaling)
{
  if(!*s) { *scaling = 1000; return true; }
  return parse_milli(s, scaling);
}

// The words of a command, from argv[first], split into fields: spaces
// and commas both separate fields; consecutive commas (or a comma at
// the end) make empty fields. Returns the number of fields, or -1 if
// the line is too long or has more than max fields.
static int split_fields(int argc, char* argv[], int first, char* line, size_t size,
                        char* field[], int max)
{
  size_t len = 0;
  for(int a=first; a<argc; ++a)
  {
    size_t l = strlen(argv[a]);
    bool sep = len && line[len-1] != ',' && argv[a][0] != ',';
    if(len + l + 1 >= size) return -1;
    if(sep) line[len++] = ',';
    memcpy(line + len, argv[a], l);
    len += l;
  }
  line[len] = 0;
  int n = 0;
  if(!len) return 0;
  char* p = line;
  for(;;)
  {
    if(n == max) return -1;
    field[n++] = p;
    char* comma = strchr(p, ',');
    if(!comma) break;
    *comma = 0;
    p = comma + 1;
  }
  return n;
}

static bool parse_flags(const char* s, uint8_t* flags)
{
  uint8_t f = 0;
  if(strcmp(s, "-") == 0) s = "";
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

// The 5 fields of a mapping: <input> <output> <layers> <scaling> <flags>.
// An empty field takes its default (keep == false: input and output
// are then required) or keeps the value already in *m (keep == true).
// *m is only changed if every field is valid; prints the error and
// returns false otherwise.
static bool parse_mapping_fields(char* const field[5], mapping_config11_t* m, bool keep, Print* out)
{
  mapping_config11_t r = *m;
  if((*field[0] || !keep) && !parse_usage(field[0], &r.source_usage)) { out->printf("Invalid input '%s' (hex usage)\r\n", field[0]); return false; }
  if((*field[1] || !keep) && !parse_usage(field[1], &r.target_usage)) { out->printf("Invalid output '%s' (hex usage)\r\n", field[1]); return false; }
  if((*field[2] || !keep) && !parse_layers(field[2], &r.layer_mask))  { out->printf("Invalid layers '%s' (0..9 separated by |, - for none)\r\n", field[2]); return false; }
  if((*field[3] || !keep) && !parse_scaling(field[3], &r.scaling))    { out->printf("Invalid scaling '%s' (decimal, 3 decimals max)\r\n", field[3]); return false; }
  if((*field[4] || !keep) && !parse_flags(field[4], &r.flags))        { out->printf("Invalid flags '%s' (s, t, d, h separated by |, - for none)\r\n", field[4]); return false; }
  *m = r;
  return true;
}

// Mapping index, below count; prints the error and returns false if not
// a number or out of range.
static bool parse_index(const char* s, uint16_t count, uint16_t* index, Print* out)
{
  char* end = nullptr;
  unsigned long n = strtoul(s, &end, 10);
  if(*s < '0' || *s > '9' || *end)
  {
    out->printf("Expected a mapping index, got '%s' (map help)\r\n", s);
    return false;
  }
  if(n >= count)
  {
    out->printf("No mapping %lu (%u mappings)\r\n", n, config_mapping_count());
    return false;
  }
  *index = (uint16_t) n;
  return true;
}

static void print_mapping_header(Print* out)
{
  out->printf("  #    input       output      layers                scaling  flags\r\n");
}

// A mapping as map takes it: the line can be typed back after "map".
static void print_mapping(Print* out, uint16_t index, const mapping_config11_t* m)
{
  char layers[2*CONFIG_NLAYERS+4];
  char flags[16];
  char scaling[16];
  layers_to_text(m->layer_mask, layers, sizeof(layers));
  flags_to_text(m->flags, flags, sizeof(flags));
  scaling_to_text(m->scaling, scaling, sizeof(scaling));
  out->printf("  %-4u 0x%08lX  0x%08lX  %-20s %8s  %s\r\n",
              index,
              (unsigned long) m->source_usage,
              (unsigned long) m->target_usage,
              layers,
              scaling,
              flags);
}

static void print_mappings(Print* out)
{
  uint16_t count = config_mapping_count();
  if(count) print_mapping_header(out);
  for(uint16_t t=0; t<count; ++t)
  {
    mapping_config11_t m;
    if(!config_get_mapping(t, &m)) break;   // cleared meanwhile
    print_mapping(out, t, &m);
  }
}

// The table was changed by the USB host between the check and the edit.
static int map_changed(Print* out)
{
  out->printf("The mappings changed meanwhile, nothing done\r\n");
  return 1;
}

static int cmd_map(int argc, char* argv[], Print* out)
{
  if(is_help(argc, argv)) { map_usage(out); return 0; }
  const uint16_t count = config_mapping_count();
  if(argc < 2)
  {
    if(count) print_mappings(out);
    else out->printf("No mapping\r\n");
    return 0;
  }

  const char* sub = argv[1];
  char line[112];
  char* field[6];
  mapping_config11_t m;
  memset(&m, 0, sizeof(m));
  uint16_t index, to;

  if(strcmp(sub, "rm") == 0)
  {
    if(argc != 3) { out->printf("Usage: map rm <index>\r\n"); return 1; }
    if(!parse_index(argv[2], count, &index, out)) return 1;
    if(!config_get_mapping(index, &m) || !config_remove_mapping(index)) return map_changed(out);
    out->printf("Removed:\r\n");
    print_mapping(out, index, &m);
    return 0;
  }
  if(strcmp(sub, "mv") == 0)
  {
    if(argc != 4) { out->printf("Usage: map mv <from> <to>\r\n"); return 1; }
    if(!parse_index(argv[2], count, &index, out) || !parse_index(argv[3], count, &to, out)) return 1;
    if(!config_move_mapping(index, to) || !config_get_mapping(to, &m)) return map_changed(out);
    out->printf("Moved %u to %u:\r\n", index, to);
    print_mapping(out, to, &m);
    return 0;
  }

  const bool add = strcmp(sub, "add") == 0;
  const bool ins = strcmp(sub, "ins") == 0;
  if(add || ins)
  {
    const int nfields = add ? 5 : 6;
    if(split_fields(argc, argv, 2, line, sizeof(line), field, 6) != nfields)
    {
      out->printf("Usage: map %s <in> <out> <layers> <scaling> <flags> (map help)\r\n",
                  add ? "add" : "ins <index>");
      return 1;
    }
    index = count;
    if(ins && !parse_index(field[0], count + 1, &index, out)) return 1;      // count: at the end
    if(!parse_mapping_fields(add ? field : field + 1, &m, false, out)) return 1;
    if(count >= CONFIG_MAX_MAPPINGS)
    {
      out->printf("Mapping table full (%u)\r\n", CONFIG_MAX_MAPPINGS);
      return 1;
    }
    if(!config_insert_mapping(index, &m)) return map_changed(out);
    print_mapping(out, index, &m);
    return 0;
  }

  if(*sub < '0' || *sub > '9')
  {
    out->printf("Unknown map command '%s' (map help)\r\n", sub);
    return 1;
  }
  // <index> alone: show; with the 5 fields: change, the empty ones keep
  // their value.
  // After "<index> " the 5 fields stand on their own, so that a leading
  // comma is an empty input: map 3 ,,0|2,, is map 3,,,0|2,,
  int n;
  if(argc > 2 && !strchr(argv[1], ','))
  {
    field[0] = argv[1];
    n = split_fields(argc, argv, 2, line, sizeof(line), field + 1, 5);
    if(n >= 0) ++n;
  }
  else
  {
    n = split_fields(argc, argv, 1, line, sizeof(line), field, 6);
  }
  if(n != 1 && n != 6)
  {
    out->printf("Usage: map <index> [<in> <out> <layers> <scaling> <flags>] (map help)\r\n");
    return 1;
  }
  if(!parse_index(field[0], count, &index, out)) return 1;
  if(!config_get_mapping(index, &m)) return map_changed(out);
  if(n == 6)
  {
    if(!parse_mapping_fields(field + 1, &m, true, out)) return 1;
    if(!config_set_mapping(index, &m)) return map_changed(out);
  }
  print_mapping(out, index, &m);
  return 0;
}

// Prints macro n (0..) as macro takes it: steps separated by spaces,
// keys of a step by |, "-" for an empty step.
static void print_macro(Print* out, uint8_t n, const config_macro_t* mac)
{
  out->printf("  macro %u", n+1);
  bool step_empty = true;
  for(uint8_t t=0; t<mac->len; ++t)
  {
    if(mac->items[t]==0)
    {
      if(step_empty) out->printf(" -");
      step_empty = true;
      continue;
    }
    out->printf(step_empty ? " 0x%08lX" : "|0x%08lX", (unsigned long) mac->items[t]);
    step_empty = false;
  }
  if(step_empty) out->printf(" -");
  out->printf("\r\n");
}

// The macros that are not empty; returns their number.
static uint8_t print_macros(Print* out)
{
  uint8_t count = 0;
  for(uint8_t n=0; n<CONFIG_NMACROS; ++n)
  {
    config_macro_t mac;
    if(!config_get_macro(n, &mac) || !mac.started || mac.len == 0) continue;
    print_macro(out, n, &mac);
    ++count;
  }
  return count;
}

// Macro number (1..CONFIG_NMACROS) to index (0..).
static bool parse_macro_number(const char* s, uint8_t* index, Print* out)
{
  char* end = nullptr;
  unsigned long n = strtoul(s, &end, 10);
  if(*s < '0' || *s > '9' || *end || n < 1 || n > CONFIG_NMACROS)
  {
    out->printf("Expected a macro number (1..%u), got '%s' (macro help)\r\n", CONFIG_NMACROS, s);
    return false;
  }
  *index = (uint8_t)(n - 1);
  return true;
}

// Appends an item (0: step separator); false when the macro is full.
static bool macro_append(config_macro_t* mac, uint32_t item)
{
  if(mac->len >= CONFIG_MACRO_MAX_ITEMS) return false;
  mac->items[mac->len++] = item;
  return true;
}

static int macro_too_long(Print* out)
{
  out->printf("Macro too long: max %u items (keys and step separators)\r\n", CONFIG_MACRO_MAX_ITEMS);
  return 1;
}

static int cmd_macro(int argc, char* argv[], Print* out)
{
  if(is_help(argc, argv)) { macro_usage(out); return 0; }
  if(argc < 2)
  {
    if(!print_macros(out)) out->printf("No macro\r\n");
    return 0;
  }

  uint8_t index;
  config_macro_t mac;
  memset(&mac, 0, sizeof(mac));
  if(strcmp(argv[1], "rm") == 0)
  {
    if(argc != 3) { out->printf("Usage: macro rm <n>\r\n"); return 1; }
    if(!parse_macro_number(argv[2], &index, out)) return 1;
    config_set_macro(index, &mac);
    out->printf("Macro %u cleared\r\n", index+1);
    return 0;
  }

  // <n>, then the steps. Static: the loop task stack is small.
  static char line[CLI_LINE_MAX_LEN+1];
  char* field[CONFIG_MACRO_MAX_ITEMS + 2];
  int n = split_fields(argc, argv, 1, line, sizeof(line), field, CONFIG_MACRO_MAX_ITEMS + 2);
  if(n < 0) return macro_too_long(out);
  if(!parse_macro_number(field[0], &index, out)) return 1;
  if(n == 1)
  {
    config_get_macro(index, &mac);
    if(mac.started && mac.len) print_macro(out, index, &mac);
    else out->printf("Macro %u is empty\r\n", index+1);
    return 0;
  }
  if(n == 2 && strcmp(field[1], "-") == 0)
  {
    out->printf("A macro needs more than one empty step; to clear it: macro rm %u\r\n", index+1);
    return 1;
  }

  // All or nothing: stored once every step is valid.
  for(int s=1; s<n; ++s)
  {
    if(s > 1 && !macro_append(&mac, 0)) return macro_too_long(out);
    if(strcmp(field[s], "-") == 0) continue;        // empty step: a pause
    for(char* key = field[s]; key; )
    {
      char* bar = strchr(key, '|');
      if(bar) *bar = 0;
      uint32_t usage;
      if(!parse_usage(key, &usage) || usage == 0)
      {
        out->printf("Invalid key '%s' in step %d (hex usage, keys separated by |)\r\n", key, s);
        return 1;
      }
      if(!macro_append(&mac, usage)) return macro_too_long(out);
      key = bar ? bar + 1 : nullptr;
    }
  }
  mac.started = 1;
  config_set_macro(index, &mac);
  print_macro(out, index, &mac);
  return 0;
}

// Time in ms (3 decimals max) to us, within [min_ms, max_ms].
static bool parse_ms(const char* s, uint32_t min_ms, uint32_t max_ms, uint32_t* us)
{
  int32_t v;
  if(!parse_milli(s, &v) || v < (int32_t)(min_ms * 1000) || v > (int32_t)(max_ms * 1000)) return false;
  *us = (uint32_t) v;
  return true;
}

static bool parse_on_off(const char* s, uint8_t* flags, uint8_t flag)
{
  if(strcmp(s, "on") == 0)  { *flags |= flag;  return true; }
  if(strcmp(s, "off") == 0) { *flags &= ~flag; return true; }
  return false;
}

// The settings as set takes them.
static void print_settings(Print* out, const config_settings_t* s)
{
  char layers[2*CONFIG_NLAYERS+4];
  char tap_hold[16], double_tap[16];
  layers_to_text(s->unmapped_passthrough_layer_mask, layers, sizeof(layers));
  out->printf("  key_passthrough=%s\r\n", layers);
  layers_to_text(s->unmapped_jog_passthrough_layer_mask, layers, sizeof(layers));
  out->printf("  jog_passthrough=%s\r\n", layers);
  scaling_to_text((int32_t) s->tap_hold_threshold, tap_hold, sizeof(tap_hold));       // us -> ms
  scaling_to_text((int32_t) s->double_tap_window, double_tap, sizeof(double_tap));
  out->printf("  tap_hold=%s double_tap=%s macro_step=%u\r\n",
              tap_hold, double_tap, s->macro_entry_duration + 1);
  out->printf("  cam_blink=%s exclusive=%s\r\n",
              (s->flags & CONFIG_FLAG_CAM_LED_BLINK) ? "on" : "off",
              (s->flags & CONFIG_FLAG_EXCLUSIVE_STICKY_LAYERS) ? "on" : "off");
}

static int cmd_set(int argc, char* argv[], Print* out)
{
  if(is_help(argc, argv)) { set_usage(out); return 0; }
  config_settings_t s;
  config_get_settings(&s);
  if(argc < 2)
  {
    print_settings(out, &s);
    return 0;
  }
  char line[160];
  char* field[8];
  int n = split_fields(argc, argv, 1, line, sizeof(line), field, 8);
  if(n <= 0)
  {
    out->printf("Too many settings or line too long (set help)\r\n");
    return 1;
  }
  // All or nothing: the settings are changed in a copy, applied at the end.
  for(int t=0; t<n; ++t)
  {
    char* name = field[t];
    char* value = strchr(name, '=');
    if(!value) { out->printf("Expected <name>=<value>, got '%s' (set help)\r\n", name); return 1; }
    *value++ = 0;
    bool ok;
    const char* hint;
    if(strcmp(name, "key_passthrough") == 0)
    {
      ok = *value && parse_layers(value, &s.unmapped_passthrough_layer_mask);
      hint = "0..9 separated by |, - for none";
    }
    else if(strcmp(name, "jog_passthrough") == 0)
    {
      ok = *value && parse_layers(value, &s.unmapped_jog_passthrough_layer_mask);
      hint = "0..9 separated by |, - for none";
    }
    else if(strcmp(name, "tap_hold") == 0)
    {
      ok = parse_ms(value, 1, 10000, &s.tap_hold_threshold);
      hint = "ms, 1..10000";
    }
    else if(strcmp(name, "double_tap") == 0)
    {
      ok = parse_ms(value, 1, 10000, &s.double_tap_window);
      hint = "ms, 1..10000";
    }
    else if(strcmp(name, "macro_step") == 0)
    {
      char* end;
      unsigned long ms = strtoul(value, &end, 10);
      ok = *value && !*end && ms >= 1 && ms <= 256;
      if(ok) s.macro_entry_duration = (uint8_t)(ms - 1);
      hint = "ms, 1..256";
    }
    else if(strcmp(name, "cam_blink") == 0)
    {
      ok = parse_on_off(value, &s.flags, CONFIG_FLAG_CAM_LED_BLINK);
      hint = "on or off";
    }
    else if(strcmp(name, "exclusive") == 0)
    {
      ok = parse_on_off(value, &s.flags, CONFIG_FLAG_EXCLUSIVE_STICKY_LAYERS);
      hint = "on or off";
    }
    else
    {
      out->printf("Unknown setting '%s' (set help)\r\n", name);
      return 1;
    }
    if(!ok)
    {
      out->printf("Invalid %s '%s' (%s)\r\n", name, value, hint);
      return 1;
    }
  }
  config_set_settings(&s);
  print_settings(out, &s);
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
  print_settings(out, &s);
  print_mappings(out);
  print_macros(out);
  return 0;
}

static int cmd_raw(int argc, char* argv[], Print* out)
{
  if(argc < 2 || is_help(argc, argv))
  {
    raw_usage(out);
    return argc < 2 ? 1 : 0;
  }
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

static int cfg_clear(const char* what, Print* out)
{
  if(strcmp(what, "all") == 0)
  {
    config_clear();
    out->printf("Config cleared: no mapping, no macro, default settings");
  }
  else if(strcmp(what, "map") == 0)
  {
    config_clear_mappings();
    out->printf("Mappings cleared");
  }
  else if(strcmp(what, "macro") == 0)
  {
    config_clear_macros();
    out->printf("Macros cleared");
  }
  else if(strcmp(what, "set") == 0)
  {
    config_reset_settings();
    out->printf("Default settings");
  }
  else
  {
    out->printf("Usage: cfg clear [all|map|macro|set], got '%s': nothing cleared\r\n", what);
    return 1;
  }
  out->printf(" (saved config unchanged)\r\n");
  return 0;
}

static int cmd_cfg(int argc, char* argv[], Print* out)
{
  if(is_help(argc, argv)) { cfg_usage(out); return 0; }
  const char* sub = (argc > 1) ? argv[1] : "show";
  const bool clear = strcmp(sub, "clear") == 0;
  if(argc > (clear ? 3 : 2))
  {
    out->printf("Too many arguments (cfg help)\r\n");
    return 1;
  }
  if(clear) return cfg_clear(argc > 2 ? argv[2] : "all", out);
  if(strcmp(sub, "show")==0) return cfg_show(out);
  if(strcmp(sub, "save")==0)
  {
    PersistConfigReturnCode r = config_persist();
    out->printf("%s\r\n", r == PersistConfigReturnCode::SUCCESS        ? "Saved to " CONFIG_FILE :
                          r == PersistConfigReturnCode::CONFIG_TOO_BIG ? "Config too big" :
                                                                         "Write error");
    return r == PersistConfigReturnCode::SUCCESS ? 0 : 1;
  }
  if(strcmp(sub, "load")==0)
  {
    if(!config_load())
    {
      out->printf("No valid saved config, current config unchanged\r\n");
      return 1;
    }
    return cfg_show(out);
  }
  if(strcmp(sub, "erase")==0)
  {
    bool ok = config_erase();
    out->printf(ok ? "Erased: built-in config at next boot ('cfg defaults' to use it now)\r\n"
                   : "Erase failed\r\n");
    return ok ? 0 : 1;
  }
  if(strcmp(sub, "defaults")==0)
  {
    config_load_defaults();
    return cfg_show(out);
  }
  out->printf("Unknown command 'cfg %s' (cfg help; config packets: raw <hex>)\r\n", sub);
  return 1;
}

void config_cli_register(CliCommands& commands)
{
  commands.add("cfg", "Whole config: cfg [show] | clear | save | load | defaults | erase (cfg help)", cmd_cfg);
  commands.add("map", "Mappings: map [<index> ...] | add | ins | mv | rm (map help)", cmd_map);
  commands.add("macro", "Macros: macro [<n> ...] | rm (macro help)", cmd_macro);
  commands.add("set", "Settings: set [<name>=<value> ...] (set help)", cmd_set);
  commands.add("raw", "Config protocol packet: raw <hex> (raw help)", cmd_raw);
}
