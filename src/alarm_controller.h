#pragma once

#include <cstdint>

#include "app_types.h"

class AlarmController {
 public:
  void begin(bool muted);
  AlarmSnapshot update(const SensorSnapshot& sample,
                       const EngineeringConfig& config, std::uint32_t nowMs);
  void acknowledge(std::uint32_t nowMs);
  void toggleMute(std::uint32_t nowMs);
  void setMuted(bool muted, std::uint32_t nowMs);

  const AlarmSnapshot& snapshot() const { return state_; }

 private:
  static bool updateHighCondition(bool wasActive, bool readingValid,
                                  float value, float threshold,
                                  float hysteresis);

  AlarmSnapshot state_;
  std::uint32_t lastChangeMs_ = 0;
};

