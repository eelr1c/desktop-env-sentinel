#include "sensor_service.h"

#include <Arduino.h>
#include <cmath>

#include "board_pins.h"

namespace {

float clampPercent(float value) {
  if (value < 0.0F) {
    return 0.0F;
  }
  if (value > 100.0F) {
    return 100.0F;
  }
  return value;
}

}  // namespace

bool SensorService::begin() {
  // The module is powered from 3.3 V. ADC_11db covers the 0-3.3 V input range.
  pinMode(pins::kLightAnalog, INPUT);
  analogSetPinAttenuation(pins::kLightAnalog, ADC_11db);

  sht31Ready_ = sht31_.begin(kSht3xAddress);
  return sht31Ready_;
}

SensorSnapshot SensorService::sample() {
  SensorSnapshot snapshot;
  snapshot.sampleSequence = ++sequence_;

  if (sht31Ready_) {
    const float temperature = sht31_.readTemperature();
    const float humidity = sht31_.readHumidity();

    snapshot.temperatureValid = std::isfinite(temperature) &&
                                temperature >= -40.0F &&
                                temperature <= 125.0F;
    snapshot.humidityValid = std::isfinite(humidity) &&
                             humidity >= 0.0F && humidity <= 100.0F;
    if (snapshot.temperatureValid) {
      snapshot.temperatureC = temperature;
    }
    if (snapshot.humidityValid) {
      snapshot.humidityPct = humidity;
    }
  }

  // This module's AO voltage falls as illumination increases. Invert the ADC
  // value so the reported relative percentage rises with perceived brightness.
  // This is a relative indication, not a calibrated lux measurement.
  const float millivolts = analogReadMilliVolts(pins::kLightAnalog);
  snapshot.lightValid = std::isfinite(millivolts);
  const float adcPercent = clampPercent(millivolts * 100.0F / 3300.0F);
  snapshot.lightPct = clampPercent(100.0F - adcPercent);

  return snapshot;
}

