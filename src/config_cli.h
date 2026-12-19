#ifndef __CONFIG_CLI_H__
#define __CONFIG_CLI_H__

#include "CliCommands.h"

// Registers the remapping config commands (<command> help for details):
//   cfg     the whole config: show, clear, save, load, defaults, erase
//   map     the mappings: list, show, change, add, ins, mv, rm
//   macro   the macros: list, show, set, rm
//   set     the settings: show, change
//   raw     feed a 32-byte config packet (64 hex digits, or 56 digits
//           and the CRC32 is appended) to the same handler as the USB
//           feature report 100, then print the answer of the following
//           read in hex
void config_cli_register(CliCommands& commands);

#endif
