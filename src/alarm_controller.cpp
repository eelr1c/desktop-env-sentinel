#include "alarm_controller.h"

void AlarmController::begin(bool muted) {
  state_ = AlarmSnapshot{};
  state_.muted = muted;
}

bool AlarmController::updateHighCondition(bool wasActive, bool readingValid,
                                          float value, float threshold,
                                          float hysteresis) {
  if (!readingValid) {
    return wasActive;
  }
  if (wasActive) {
    return value > (threshold - hysteresis);
  }
  return value >= threshold;
}

AlarmSnapshot AlarmController::update(const SensorSnapshot& sample,
                                      const EngineeringConfig& config,
                                      std::uint32_t nowMs) {
  const bool temperatureWasActive =
      (state_.conditions & kAlarmTemperature) != 0;
  const bool humidityWasActive = (state_.conditions & kAlarmHumidity) != 0;
  const bool lightWasActive = (state_.conditions & kAlarmLight) != 0;

  const bool temperatureActive = updateHighCondition(
      temperatureWasActive, sample.temperatureValid, sample.temperatureC,
      config.temperatureHighC, config.temperatureHysteresisC);
  const bool humidityActive = updateHighCondition(
      humidityWasActive, sample.humidityValid, sample.humidityPct,
      config.humidityHighPct, config.humidityHysteresisPct);
  const bool lightActive = updateHighCondition(
      lightWasActive, sample.lightValid, sample.lightPct,
      config.lightHighPct, config.lightHysteresisPct);

  std::uint8_t conditions = 0;
  if (temperatureActive) {
    conditions |= kAlarmTemperature;
  }
  if (humidityActive) {
    conditions |= kAlarmHumidity;
  }
  if (lightActive) {
    conditions |= kAlarmLight;
  }

  const std::uint8_t newConditions = conditions & ~state_.conditions;
  if (newConditions != 0) {
    // A newly entered condition always needs a fresh acknowledgement, even
    // when another condition was already acknowledged.
    state_.acknowledged = false;
    lastChangeMs_ = nowMs;
  }

  state_.conditions = conditions;
  state_.active = conditions != 0;
  if (!state_.active) {
    state_.acknowledged = false;
  }
  state_.buzzerOutput =
      state_.active && !state_.acknowledged && !state_.muted;
  return state_;
}

void AlarmController::acknowledge(std::uint32_t nowMs) {
  if (!state_.active) {
    return;
  }
  state_.acknowledged = true;
  state_.buzzerOutput = false;
  lastChangeMs_ = nowMs;
}

void AlarmController::toggleMute(std::uint32_t nowMs) {
  setMuted(!state_.muted, nowMs);
}

void AlarmController::setMuted(bool muted, std::uint32_t nowMs) {
  state_.muted = muted;
  state_.buzzerOutput =
      state_.active && !state_.acknowledged && !state_.muted;
  lastChangeMs_ = nowMs;
}

