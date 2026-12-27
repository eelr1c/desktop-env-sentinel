#pragma once

#include <PubSubClient.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <atomic>
#include <cstdint>

#include "app_types.h"

class MqttService {
 public:
  bool begin();
  void updateState(const SensorSnapshot& sensor, const AlarmSnapshot& alarm,
                   const NetworkSnapshot& network, std::uint64_t uptimeSeconds);

  bool enabled() const { return enabled_; }
  bool connected() const { return connected_.load(); }

 private:
  struct ServiceState {
    SensorSnapshot sensor;
    AlarmSnapshot alarm;
    NetworkSnapshot network;
    std::uint64_t uptimeSeconds = 0;
  };

  static void taskEntry(void* context);
  void run();
  void configureClient();
  ServiceState stateCopy() const;

  bool publishStatus(const ServiceState& state);
  bool publishTelemetry(const ServiceState& state);
  bool publishAlarmEvent(const ServiceState& state);
  static std::uint16_t alarmSignature(const AlarmSnapshot& alarm);

  WiFiClient networkClient_;
  PubSubClient mqttClient_{networkClient_};
  SemaphoreHandle_t stateMutex_ = nullptr;
  ServiceState state_;

  char telemetryTopic_[96] = {};
  char eventTopic_[96] = {};
  char statusTopic_[96] = {};
  char commandTopic_[96] = {};
  char clientId_[48] = {};
  char offlineStatus_[160] = {};

  bool enabled_ = false;
  std::atomic<bool> connected_{false};
};

