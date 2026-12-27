#pragma once

#include <Adafruit_SSD1306.h>
#include <memory>

#include "app_types.h"

class DisplayService {
 public:
  bool begin();
  void showBootStatus(bool oledReady, bool sensorReady);
  void showLive(const SensorSnapshot& sample, const AlarmSnapshot& alarm,
                std::uint64_t uptimeSeconds);
  void showThresholds(const EngineeringConfig& config, ThresholdField field,
                      bool editing, const char* input);
  void showAlarm(const AlarmSnapshot& alarm,
                 const EngineeringConfig& config);
  void showNetwork(const NetworkSnapshot& network,
                   std::uint64_t uptimeSeconds);

 private:
  void header(const char* title);
  void line(std::uint8_t row, const char* text);

  std::unique_ptr<Adafruit_SSD1306> display_;
  bool ready_ = false;
};

