#include "config_store.h"

#include <cmath>

namespace {

constexpr char kNamespace[] = "env-sentinel";
constexpr std::uint32_t kConfigSchema = 1;

bool inRange(float value, float minimum, float maximum) {
  return std::isfinite(value) && value >= minimum && value <= maximum;
}

}  // namespace

bool ConfigStore::begin() {
  ready_ = preferences_.begin(kNamespace, false);
  return ready_;
}

EngineeringConfig ConfigStore::load() {
  EngineeringConfig config;
  if (!ready_ || preferences_.getUInt("schema", 0) != kConfigSchema) {
    return config;
  }

  config.temperatureHighC =
      preferences_.getFloat("tempHigh", config.temperatureHighC);
  config.humidityHighPct =
      preferences_.getFloat("humidHigh", config.humidityHighPct);
  config.lightHighPct =
      preferences_.getFloat("lightHigh", config.lightHighPct);
  config.muted = preferences_.getBool("muted", config.muted);

  if (!isValid(config)) {
    return EngineeringConfig{};
  }
  return config;
}

bool ConfigStore::save(const EngineeringConfig& config) {
  if (!ready_ || !isValid(config)) {
    return false;
  }

  preferences_.putUInt("schema", kConfigSchema);
  preferences_.putFloat("tempHigh", config.temperatureHighC);
  preferences_.putFloat("humidHigh", config.humidityHighPct);
  preferences_.putFloat("lightHigh", config.lightHighPct);
  preferences_.putBool("muted", config.muted);
  return true;
}

bool ConfigStore::isValid(const EngineeringConfig& config) {
  return inRange(config.temperatureHighC, 0.0F, 80.0F) &&
         inRange(config.humidityHighPct, 1.0F, 100.0F) &&
         inRange(config.lightHighPct, 1.0F, 100.0F);
}

