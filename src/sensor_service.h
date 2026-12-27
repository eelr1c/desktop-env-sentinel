#pragma once

#include <Adafruit_SHT31.h>

#include "app_types.h"

class SensorService {
 public:
  bool begin();
  SensorSnapshot sample();

 private:
  Adafruit_SHT31 sht31_;
  bool sht31Ready_ = false;
  std::uint32_t sequence_ = 0;
};

