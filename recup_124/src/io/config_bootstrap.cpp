#include "config_bootstrap.h"

#include <Arduino.h>
#include <FS.h>

extern void local_config();
extern void ParseSet(char* Set_array);
extern bool readFile(fs::FS& fs, const char* path);
extern char file_to_char[220];

void ConfigBootstrap::loadFromSD(fs::FS& sd) {
  // Must preserve legacy behavior/order: local defaults first, then SD overrides.
  local_config();

  if (readFile(sd, "/stID.txt")) {
    ParseSet(file_to_char);
  }
  if (readFile(sd, "/wifi.txt")) {
    ParseSet(file_to_char);
  }
  if (readFile(sd, "/custom.txt")) {
    ParseSet(file_to_char);
  }
  if (readFile(sd, "/eng_soft.txt")) {
    ParseSet(file_to_char);
  }
  if (readFile(sd, "/eng_hard.txt")) {
    ParseSet(file_to_char);
  }
  if (readFile(sd, "/heat_table.txt")) {
    ParseSet(file_to_char);
  }
  if (readFile(sd, "/cool_table.txt")) {
    ParseSet(file_to_char);
  }
}

