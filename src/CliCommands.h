#ifndef __CLI_COMMANDS_H__
#define __CLI_COMMANDS_H__

#include <Arduino.h>
#include "Cli.h"

//--------------------------------------------------------
// Command registry for the CLI.
//
// Each command has a name, a one-line help text and a
// handler called with the command line split into words
// (argv[0] is the command name). Words are separated by
// spaces or tabs; there is no quoting.
//
// A built-in "help" command lists the registered commands.
//--------------------------------------------------------

#define CLI_MAX_COMMANDS  16
#define CLI_MAX_ARGS      16
#define CLI_LINE_MAX_LEN  255

// Returns 0 on success, anything else on error (the registry
// prints nothing more: the handler reports its own errors).
typedef int (*cli_cmd_handler_t)(int argc, char* argv[], Print* out);

typedef struct {
  const char*        name;
  const char*        help;
  cli_cmd_handler_t  handler;
} cli_cmd_t;

class CliCommands : public CliCmdHandler
{
public:
  CliCommands();

  // Registers a command. Returns false if the registry is full
  // or a command with the same name already exists.
  bool add(const char* name, const char* help, cli_cmd_handler_t handler);
  bool add(const cli_cmd_t& cmd) { return add(cmd.name, cmd.help, cmd.handler); }

  const cli_cmd_t* find(const char* name) const;

  // CliCmdHandler
  void process(const char* cmd, Print* output, Cli* cli) override;

  void printHelp(Print* out) const;

private:
  cli_cmd_t _cmds[CLI_MAX_COMMANDS];
  uint8_t   _count;

  // Working copy of the command line: it is split in place, and
  // the Cli keeps the original line for its history.
  char      _line[CLI_LINE_MAX_LEN+1];
};

#endif
