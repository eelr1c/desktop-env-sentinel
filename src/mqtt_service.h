#pragma once

#include <PubSubClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>

#include <atomic>
#include <cstdint>

#include "app_types.h"
#include "control_types.h"

class MqttService {
 public:
  bool begin();
  void updateState(const SensorSnapshot& sensor, const AlarmSnapshot& alarm,
                   const EngineeringConfig& config,
                   const NetworkSnapshot& network, std::uint64_t uptimeSeconds);

  bool pollCommand(RemoteCommand& command);
  bool queueResult(const CommandResult& result);

  bool enabled() const { return enabled_; }
  bool connected() const { return connected_.load(); }

 private:
  struct ServiceState {
    SensorSnapshot sensor;
    AlarmSnapshot alarm;
    EngineeringConfig config;
    NetworkSnapshot network;
    std::uint64_t uptimeSeconds = 0;
  };

  static void taskEntry(void* context);
  static void messageCallback(char* topic, uint8_t* payload,
                              unsigned int length);
  void run();
  void configureClient();
  void handleIncomingCommand(const char* topic, const uint8_t* payload,
                             std::size_t length);
  ServiceState stateCopy() const;

  bool publishStatus(const ServiceState& state);
  bool publishTelemetry(const ServiceState& state);
  bool publishAlarmEvent(const ServiceState& state);
  bool publishCommandResult(const CommandResult& result,
                            const ServiceState& state);
  static std::uint16_t alarmSignature(const AlarmSnapshot& alarm);

  static MqttService* activeInstance_;

  WiFiClientSecure networkClient_;
  PubSubClient mqttClient_{networkClient_};
  SemaphoreHandle_t stateMutex_ = nullptr;
  QueueHandle_t commandQueue_ = nullptr;
  QueueHandle_t resultQueue_ = nullptr;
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

