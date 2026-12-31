#include "mqtt_service.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include <cstdio>
#include <cstring>

#include "app_config.h"
#include "net_certs.h"

MqttService* MqttService::activeInstance_ = nullptr;

namespace {

constexpr std::size_t kJsonPayloadSize = 768;
constexpr std::size_t kIncomingPayloadSize = 512;
constexpr std::uint32_t kTaskPollMs = 20;

const char* mqttStateText(int state) {
  switch (state) {
    case MQTT_CONNECTION_TIMEOUT: return "connection timeout";
    case MQTT_CONNECTION_LOST: return "connection lost";
    case MQTT_CONNECT_FAILED: return "connect failed";
    case MQTT_DISCONNECTED: return "disconnected";
    case MQTT_CONNECTED: return "connected";
    case MQTT_CONNECT_BAD_PROTOCOL: return "bad protocol";
    case MQTT_CONNECT_BAD_CLIENT_ID: return "bad client id";
    case MQTT_CONNECT_UNAVAILABLE: return "broker unavailable";
    case MQTT_CONNECT_BAD_CREDENTIALS: return "bad credentials";
    case MQTT_CONNECT_UNAUTHORIZED: return "not authorized";
    default: return "unknown";
  }
}

void copyText(char* destination, std::size_t capacity, const char* source) {
  if (capacity == 0) {
    return;
  }
  if (source == nullptr) {
    destination[0] = '\0';
    return;
  }
  std::snprintf(destination, capacity, "%s", source);
}

const char* thresholdFieldName(ThresholdField field) {
  switch (field) {
    case ThresholdField::kTemperatureHigh: return "temperature";
    case ThresholdField::kHumidityHigh: return "humidity";
    case ThresholdField::kLightHigh: return "light";
    case ThresholdField::kCount: return "unknown";
  }
  return "unknown";
}

const char* sourceName(ControlSource source) {
  switch (source) {
    case ControlSource::kKeypad: return "keypad";
    case ControlSource::kMqtt: return "mqtt";
    case ControlSource::kWeb: return "web";
  }
  return "unknown";
}

bool textEqualsIgnoreCase(const char* left, const char* right) {
  return left != nullptr && right != nullptr && strcasecmp(left, right) == 0;
}

}  // namespace

bool MqttService::begin() {
  stateMutex_ = xSemaphoreCreateMutex();
  commandQueue_ = xQueueCreate(8, sizeof(RemoteCommand));
  resultQueue_ = xQueueCreate(8, sizeof(CommandResult));
  if (stateMutex_ == nullptr || commandQueue_ == nullptr ||
      resultQueue_ == nullptr) {
    Serial.println("[MQTT] Failed to create communication primitives");
    return false;
  }

  activeInstance_ = this;
  enabled_ = true;
  const BaseType_t created = xTaskCreatePinnedToCore(
      taskEntry, "environment-mqtt", 10240, this, 1, nullptr, 0);
  if (created != pdPASS) {
    enabled_ = false;
    activeInstance_ = nullptr;
    Serial.println("[MQTT] Failed to create background task");
    return false;
  }
  return true;
}

void MqttService::taskEntry(void* context) {
  static_cast<MqttService*>(context)->run();
}

void MqttService::updateState(const SensorSnapshot& sensor,
                              const AlarmSnapshot& alarm,
                              const EngineeringConfig& config,
                              const NetworkSnapshot& network,
                              std::uint64_t uptimeSeconds) {
  if (stateMutex_ == nullptr) {
    return;
  }
  xSemaphoreTake(stateMutex_, portMAX_DELAY);
  state_.sensor = sensor;
  state_.alarm = alarm;
  state_.config = config;
  state_.network = network;
  state_.uptimeSeconds = uptimeSeconds;
  xSemaphoreGive(stateMutex_);
}

MqttService::ServiceState MqttService::stateCopy() const {
  ServiceState copy;
  if (stateMutex_ == nullptr) {
    return copy;
  }
  xSemaphoreTake(stateMutex_, portMAX_DELAY);
  copy = state_;
  xSemaphoreGive(stateMutex_);
  return copy;
}

bool MqttService::pollCommand(RemoteCommand& command) {
  return commandQueue_ != nullptr &&
         xQueueReceive(commandQueue_, &command, 0) == pdTRUE;
}

bool MqttService::queueResult(const CommandResult& result) {
  if (resultQueue_ == nullptr ||
      xQueueSend(resultQueue_, &result, 0) != pdTRUE) {
    Serial.println("[MQTT] Command result queue full");
    return false;
  }
  return true;
}

void MqttService::configureClient() {
  std::snprintf(telemetryTopic_, sizeof(telemetryTopic_), "%s/telemetry",
                app_config::kMqttTopicRoot);
  std::snprintf(eventTopic_, sizeof(eventTopic_), "%s/event",
                app_config::kMqttTopicRoot);
  std::snprintf(statusTopic_, sizeof(statusTopic_), "%s/status",
                app_config::kMqttTopicRoot);
  std::snprintf(commandTopic_, sizeof(commandTopic_), "%s/cmd",
                app_config::kMqttTopicRoot);

  const std::uint32_t shortChipId =
      static_cast<std::uint32_t>(ESP.getEfuseMac() & 0x00FFFFFFULL);
  std::snprintf(clientId_, sizeof(clientId_), "env-sentinel-%06lX",
                static_cast<unsigned long>(shortChipId));
  std::snprintf(offlineStatus_, sizeof(offlineStatus_),
                R"({"device":"%s","online":false})",
                app_config::kMqttDeviceId);

  networkClient_.setCACert(kDigiCertGlobalRootG2);
  mqttClient_.setServer(app_config::kMqttHost, app_config::kMqttPort);
  mqttClient_.setKeepAlive(30);
  mqttClient_.setSocketTimeout(4);
  mqttClient_.setCallback(messageCallback);
  if (!mqttClient_.setBufferSize(1024)) {
    Serial.println("[MQTT] Failed to allocate 1024-byte packet buffer");
  }
}

void MqttService::messageCallback(char* topic, uint8_t* payload,
                                  unsigned int length) {
  if (activeInstance_ != nullptr) {
    activeInstance_->handleIncomingCommand(topic, payload, length);
  }
}

void MqttService::handleIncomingCommand(const char* topic,
                                        const uint8_t* payload,
                                        std::size_t length) {
  if (!textEqualsIgnoreCase(topic, commandTopic_)) {
    return;
  }

  RemoteCommand command;
  if (length == 0 || length >= kIncomingPayloadSize) {
    copyText(command.error, sizeof(command.error),
             length == 0 ? "empty_payload" : "payload_too_large");
    xQueueSend(commandQueue_, &command, 0);
    return;
  }

  char json[kIncomingPayloadSize];
  memcpy(json, payload, length);
  json[length] = '\0';

  JsonDocument document;
  const DeserializationError parseError = deserializeJson(document, json);
  if (parseError || !document.is<JsonObject>()) {
    copyText(command.error, sizeof(command.error), "invalid_json");
    xQueueSend(commandQueue_, &command, 0);
    return;
  }

  const JsonVariantConst idValue = document["cmd_id"];
  if (!idValue.is<const char*>() || strlen(idValue.as<const char*>()) == 0) {
    copyText(command.error, sizeof(command.error), "missing_cmd_id");
    xQueueSend(commandQueue_, &command, 0);
    return;
  }
  const char* commandId = idValue.as<const char*>();
  if (strlen(commandId) >= sizeof(command.commandId)) {
    copyText(command.error, sizeof(command.error), "cmd_id_too_long");
    xQueueSend(commandQueue_, &command, 0);
    return;
  }
  copyText(command.commandId, sizeof(command.commandId), commandId);

  const JsonVariantConst nameValue = document["cmd"];
  if (!nameValue.is<const char*>() || strlen(nameValue.as<const char*>()) == 0) {
    copyText(command.error, sizeof(command.error), "missing_command");
    xQueueSend(commandQueue_, &command, 0);
    return;
  }
  const char* name = nameValue.as<const char*>();
  if (strlen(name) >= sizeof(command.command)) {
    copyText(command.error, sizeof(command.error), "command_too_long");
    xQueueSend(commandQueue_, &command, 0);
    return;
  }
  copyText(command.command, sizeof(command.command), name);

  if (strcmp(name, "set_threshold") == 0) {
    const JsonVariantConst fieldValue = document["field"];
    const char* field = fieldValue.is<const char*>()
                            ? fieldValue.as<const char*>()
                            : nullptr;
    if (field != nullptr && strcmp(field, "temperature") == 0) {
      command.field = ThresholdField::kTemperatureHigh;
    } else if (field != nullptr && strcmp(field, "humidity") == 0) {
      command.field = ThresholdField::kHumidityHigh;
    } else if (field != nullptr && strcmp(field, "light") == 0) {
      command.field = ThresholdField::kLightHigh;
    } else {
      copyText(command.error, sizeof(command.error), "invalid_field");
      xQueueSend(commandQueue_, &command, 0);
      return;
    }

    const JsonVariantConst value = document["value"];
    if (!value.is<float>() || value.is<bool>()) {
      copyText(command.error, sizeof(command.error), "invalid_value");
      xQueueSend(commandQueue_, &command, 0);
      return;
    }
    command.kind = RemoteCommandKind::kSetThreshold;
    command.value = value.as<float>();
    command.valueValid = true;
  } else if (strcmp(name, "set_mute") == 0) {
    const JsonVariantConst value = document["value"];
    if (!value.is<bool>()) {
      copyText(command.error, sizeof(command.error), "invalid_value");
      xQueueSend(commandQueue_, &command, 0);
      return;
    }
    command.kind = RemoteCommandKind::kSetMuted;
    command.value = value.as<bool>() ? 1.0F : 0.0F;
    command.valueValid = true;
  } else if (strcmp(name, "ack_alarm") == 0) {
    command.kind = RemoteCommandKind::kAckAlarm;
  } else {
    copyText(command.error, sizeof(command.error), "unsupported_command");
    xQueueSend(commandQueue_, &command, 0);
    return;
  }

  if (xQueueSend(commandQueue_, &command, 0) != pdTRUE) {
    Serial.println("[MQTT] Command queue full; command dropped");
  }
}

std::uint16_t MqttService::alarmSignature(const AlarmSnapshot& alarm) {
  return static_cast<std::uint16_t>(alarm.conditions) |
         (alarm.active ? 1U << 8 : 0U) |
         (alarm.acknowledged ? 1U << 9 : 0U) |
         (alarm.muted ? 1U << 10 : 0U);
}

bool MqttService::publishStatus(const ServiceState& state) {
  char ip[16] = "";
  if (state.network.hasIpAddress) {
    std::snprintf(ip, sizeof(ip), "%u.%u.%u.%u", state.network.ipAddress[0],
                  state.network.ipAddress[1], state.network.ipAddress[2],
                  state.network.ipAddress[3]);
  }

  JsonDocument document;
  document["device"] = app_config::kMqttDeviceId;
  document["online"] = true;
  document["ip"] = ip;
  document["rssi"] = state.network.wifiRssi;
  document["uptime"] = state.uptimeSeconds;
  document["timeSource"] = "uptime";
  document["tls"] = true;

  char payload[kJsonPayloadSize];
  const std::size_t size = serializeJson(document, payload, sizeof(payload));
  if (size == 0 || !mqttClient_.publish(statusTopic_, payload, true)) {
    Serial.println("[MQTT] Status publish failed");
    return false;
  }
  return true;
}

bool MqttService::publishTelemetry(const ServiceState& state) {
  JsonDocument document;
  document["device"] = app_config::kMqttDeviceId;
  document["time"] = state.uptimeSeconds;
  document["timeSource"] = "uptime";
  if (state.sensor.temperatureValid) {
    document["temperature"] = state.sensor.temperatureC;
  } else {
    document["temperature"] = nullptr;
  }
  if (state.sensor.humidityValid) {
    document["humidity"] = state.sensor.humidityPct;
  } else {
    document["humidity"] = nullptr;
  }
  if (state.sensor.lightValid) {
    document["light"] = state.sensor.lightPct;
  } else {
    document["light"] = nullptr;
  }
  document["alarm"] = state.alarm.active;
  document["alarmAck"] = state.alarm.acknowledged;
  document["muted"] = state.alarm.muted;
  document["alarmConditions"] = state.alarm.conditions;
  document["temperatureHigh"] = state.config.temperatureHighC;
  document["humidityHigh"] = state.config.humidityHighPct;
  document["lightHigh"] = state.config.lightHighPct;
  document["rssi"] = state.network.wifiRssi;
  document["uptime"] = state.uptimeSeconds;
  document["sampleSeq"] = state.sensor.sampleSequence;

  char payload[kJsonPayloadSize];
  const std::size_t size = serializeJson(document, payload, sizeof(payload));
  if (size == 0 || !mqttClient_.publish(telemetryTopic_, payload, false)) {
    Serial.println("[MQTT] Telemetry publish failed");
    return false;
  }
  return true;
}

bool MqttService::publishAlarmEvent(const ServiceState& state) {
  JsonDocument document;
  document["device"] = app_config::kMqttDeviceId;
  document["time"] = state.uptimeSeconds;
  document["type"] = "alarm";
  document["active"] = state.alarm.active;
  document["acknowledged"] = state.alarm.acknowledged;
  document["muted"] = state.alarm.muted;
  document["conditions"] = state.alarm.conditions;

  char payload[kJsonPayloadSize];
  const std::size_t size = serializeJson(document, payload, sizeof(payload));
  if (size == 0 || !mqttClient_.publish(eventTopic_, payload, false)) {
    Serial.println("[MQTT] Event publish failed");
    return false;
  }
  return true;
}

bool MqttService::publishCommandResult(const CommandResult& result,
                                       const ServiceState& state) {
  JsonDocument document;
  document["device"] = app_config::kMqttDeviceId;
  document["time"] = state.uptimeSeconds;
  const bool remoteCommand = result.source == ControlSource::kMqtt;
  document["type"] = remoteCommand ? "command_result" : "control_event";
  if (remoteCommand || result.commandId[0] != '\0') {
    document["cmd_id"] = result.commandId;
  }
  if (result.command[0] != '\0') {
    document["cmd"] = result.command;
  }
  document["source"] = sourceName(result.source);
  document["ok"] = result.ok;
  if (!result.ok && result.error[0] != '\0') {
    document["error"] = result.error;
  }
  if (result.hasField) {
    document["field"] = thresholdFieldName(result.field);
    document["value"] = result.value;
  }
  document["alarm"] = state.alarm.active;
  document["alarmAck"] = state.alarm.acknowledged;
  document["muted"] = state.alarm.muted;
  document["temperatureHigh"] = state.config.temperatureHighC;
  document["humidityHigh"] = state.config.humidityHighPct;
  document["lightHigh"] = state.config.lightHighPct;
  document["uptime"] = state.uptimeSeconds;

  char payload[kJsonPayloadSize];
  const std::size_t size = serializeJson(document, payload, sizeof(payload));
  if (size == 0 || !mqttClient_.publish(eventTopic_, payload, false)) {
    Serial.println("[MQTT] Command result publish failed");
    return false;
  }
  return true;
}

void MqttService::run() {
  configureClient();
  Serial.printf("[MQTT] Background task started; root=%s client=%s tls=on\n",
                app_config::kMqttTopicRoot, clientId_);

  bool wifiWasConnected = false;
  std::uint32_t retryDelayMs = app_config::kMqttInitialRetryMs;
  std::uint32_t nextAttemptMs = 0;
  std::uint32_t lastTelemetryMs = 0;
  std::uint16_t lastPublishedAlarmSignature = 0xFFFFU;

  while (true) {
    if (WiFi.status() != WL_CONNECTED) {
      if (wifiWasConnected) {
        Serial.println("[MQTT] Waiting for WiFi; local functions continue");
      }
      wifiWasConnected = false;
      connected_.store(false);
      retryDelayMs = app_config::kMqttInitialRetryMs;
      delay(100);
      continue;
    }

    if (!wifiWasConnected) {
      wifiWasConnected = true;
      retryDelayMs = app_config::kMqttInitialRetryMs;
      nextAttemptMs = millis();
    }

    const std::uint32_t nowMs = millis();
    if (mqttClient_.connected()) {
      if (!mqttClient_.loop()) {
        connected_.store(false);
        nextAttemptMs = nowMs + retryDelayMs;
        Serial.printf("[MQTT] Connection lost; retry in %lu ms, state=%s\n",
                      static_cast<unsigned long>(retryDelayMs),
                      mqttStateText(mqttClient_.state()));
        retryDelayMs = (retryDelayMs * 2U < app_config::kMqttMaximumRetryMs)
                           ? retryDelayMs * 2U
                           : app_config::kMqttMaximumRetryMs;
      } else {
        CommandResult result;
        while (xQueueReceive(resultQueue_, &result, 0) == pdTRUE) {
          publishCommandResult(result, stateCopy());
        }

        const ServiceState state = stateCopy();
        const std::uint16_t signature = alarmSignature(state.alarm);
        if (signature != lastPublishedAlarmSignature) {
          if (publishAlarmEvent(state)) {
            lastPublishedAlarmSignature = signature;
          }
        }
        if (lastTelemetryMs == 0 ||
            (nowMs - lastTelemetryMs) >= app_config::kMqttTelemetryPeriodMs) {
          if (publishTelemetry(state)) {
            lastTelemetryMs = nowMs;
          }
        }
      }
    } else {
      if (connected_.exchange(false)) {
        Serial.println("[MQTT] Socket closed unexpectedly");
        nextAttemptMs = nowMs + retryDelayMs;
      }

      if (static_cast<std::int32_t>(nowMs - nextAttemptMs) < 0) {
        delay(kTaskPollMs);
        continue;
      }

      Serial.printf("[MQTT] Connecting to %s:%u as %s\n",
                    app_config::kMqttHost,
                    static_cast<unsigned>(app_config::kMqttPort), clientId_);
      if (mqttClient_.connect(clientId_, statusTopic_, 1, true,
                              offlineStatus_)) {
        connected_.store(true);
        retryDelayMs = app_config::kMqttInitialRetryMs;
        Serial.printf("[MQTT] Connected via %s; subscribing to %s\n",
                      networkClient_.remoteIP().toString().c_str(),
                      commandTopic_);

        if (!mqttClient_.subscribe(commandTopic_, 1)) {
          Serial.println("[MQTT] Command subscription failed");
        }

        const ServiceState state = stateCopy();
        publishStatus(state);
        if (publishAlarmEvent(state)) {
          lastPublishedAlarmSignature = alarmSignature(state.alarm);
        }
        if (publishTelemetry(state)) {
          lastTelemetryMs = millis();
        }
      } else {
        const std::uint32_t failedAtMs = millis();
        nextAttemptMs = failedAtMs + retryDelayMs;
        Serial.printf("[MQTT] Connect failed; state=%s retry in %lu ms\n",
                      mqttStateText(mqttClient_.state()),
                      static_cast<unsigned long>(retryDelayMs));
        retryDelayMs = (retryDelayMs * 2U < app_config::kMqttMaximumRetryMs)
                           ? retryDelayMs * 2U
                           : app_config::kMqttMaximumRetryMs;
      }
    }

    delay(kTaskPollMs);
  }
}

