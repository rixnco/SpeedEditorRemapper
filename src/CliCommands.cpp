#include "CliCommands.h"

static const char* const HELP_NAME = "help";
static const char* const HELP_HELP = "List the commands";

CliCommands::CliCommands() :
  _count(0)
{
  memset(_cmds, 0, sizeof(_cmds));
  memset(_line, 0, sizeof(_line));
}

bool CliCommands::add(const char* name, const char* help, cli_cmd_handler_t handler)
{
  if(!name || !*name || !handler) return false;
  if(_count >= CLI_MAX_COMMANDS) return false;
  if(strcmp(name, HELP_NAME)==0 || find(name)) return false;

  _cmds[_count].name    = name;
  _cmds[_count].help    = help ? help : "";
  _cmds[_count].handler = handler;
  ++_count;
  return true;
}

const cli_cmd_t* CliCommands::find(const char* name) const
{
  for(uint8_t t=0; t<_count; ++t)
  {
    if(strcmp(_cmds[t].name, name)==0) return &_cmds[t];
  }
  return nullptr;
}

void CliCommands::printHelp(Print* out) const
{
  size_t width = strlen(HELP_NAME);
  for(uint8_t t=0; t<_count; ++t)
  {
    size_t len = strlen(_cmds[t].name);
    if(len > width) width = len;
  }

  out->printf("  %-*s  %s\r\n", (int)width, HELP_NAME, HELP_HELP);
  for(uint8_t t=0; t<_count; ++t)
  {
    out->printf("  %-*s  %s\r\n", (int)width, _cmds[t].name, _cmds[t].help);
  }
}

void CliCommands::process(const char* cmd, Print* output, Cli* cli)
{
  (void) cli;

  strncpy(_line, cmd, CLI_LINE_MAX_LEN);
  _line[CLI_LINE_MAX_LEN] = 0;

  // Split the line into words, in place.
  char* argv[CLI_MAX_ARGS+1];
  int   argc = 0;
  char* p = _line;
  while(*p)
  {
    while(*p==' ' || *p=='\t') *p++ = 0;
    if(!*p) break;
    if(argc >= CLI_MAX_ARGS)
    {
      output->printf("Too many arguments (max %d)\r\n", CLI_MAX_ARGS-1);
      return;
    }
    argv[argc++] = p;
    while(*p && *p!=' ' && *p!='\t') ++p;
  }
  argv[argc] = nullptr;

  if(argc==0) return;

  if(strcmp(argv[0], HELP_NAME)==0)
  {
    printHelp(output);
    return;
  }

  const cli_cmd_t* c = find(argv[0]);
  if(!c)
  {
    output->printf("Unknown command '%s'. Type 'help' for the list of commands.\r\n", argv[0]);
    return;
  }

  c->handler(argc, argv, output);
}
