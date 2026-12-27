#pragma once

#include <cstdint>

struct EngineeringConfig {
  float temperatureHighC = 35.0F;
  float humidityHighPct = 80.0F;
  float lightHighPct = 85.0F;
  bool muted = false;

  float temperatureHysteresisC = 1.0F;
  float humidityHysteresisPct = 5.0F;
  float lightHysteresisPct = 10.0F;
};

struct SensorSnapshot {
  float temperatureC = 0.0F;
  float humidityPct = 0.0F;
  float lightPct = 0.0F;
  bool temperatureValid = false;
  bool humidityValid = false;
  bool lightValid = false;
  std::uint32_t sampleSequence = 0;
};

struct AlarmSnapshot {
  bool active = false;
  bool acknowledged = false;
  bool muted = false;
  bool buzzerOutput = false;
  std::uint8_t conditions = 0;
};

enum class WifiConnectionState : std::uint8_t {
  kDisabled = 0,
  kConnecting,
  kConnected,
  kWaitingRetry,
};

struct NetworkSnapshot {
  WifiConnectionState wifiState = WifiConnectionState::kDisabled;
  bool hasIpAddress = false;
  std::uint8_t ipAddress[4] = {0, 0, 0, 0};
  std::int8_t wifiRssi = -127;
  std::uint32_t wifiAttemptCount = 0;
  bool mqttEnabled = false;
  bool mqttConnected = false;
};

enum class DisplayPage : std::uint8_t {
  kLive = 0,
  kThresholds,
  kAlarm,
  kNetwork,
  kCount,
};

enum class ThresholdField : std::uint8_t {
  kTemperatureHigh = 0,
  kHumidityHigh,
  kLightHigh,
  kCount,
};

constexpr std::uint8_t kAlarmTemperature = 1U << 0;
constexpr std::uint8_t kAlarmHumidity = 1U << 1;
constexpr std::uint8_t kAlarmLight = 1U << 2;


