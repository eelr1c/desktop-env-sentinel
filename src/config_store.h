#pragma once

#include <Preferences.h>

#include "app_types.h"

class ConfigStore {
 public:
  bool begin();
  EngineeringConfig load();
  bool save(const EngineeringConfig& config);

 private:
  static bool isValid(const EngineeringConfig& config);

  Preferences preferences_;
  bool ready_ = false;
};

