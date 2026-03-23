#ifndef CONFIG_BOOTSTRAP_H
#define CONFIG_BOOTSTRAP_H

#include <FS.h>

class ConfigBootstrap {
public:
  // Loads SD config files in legacy order and applies them via ParseSet()
  // (including local_config() defaults).
  static void loadFromSD(fs::FS& sd);
};

#endif // CONFIG_BOOTSTRAP_H

