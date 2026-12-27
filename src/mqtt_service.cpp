#include "mqtt_service.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include <cstdio>

#include "app_config.h"

namespace {

constexpr std::size_t kJsonPayloadSize = 640;
constexpr std::uint32_t kTaskPollMs = 20;

const char* mqttStateText(int state) {
  switch (state) {
    case MQTT_CONNECTION_TIMEOUT:
      return "connection timeout";
    case MQTT_CONNECTION_LOST:
      return "connection lost";
    case MQTT_CONNECT_FAILED:
      return "connect failed";
    case MQTT_DISCONNECTED:
      return "disconnected";
    case MQTT_CONNECTED:
      return "connected";
    case MQTT_CONNECT_BAD_PROTOCOL:
      return "bad protocol";
    case MQTT_CONNECT_BAD_CLIENT_ID:
      return "bad client id";
    case MQTT_CONNECT_UNAVAILABLE:
      return "broker unavailable";
    case MQTT_CONNECT_BAD_CREDENTIALS:
      return "bad credentials";
    case MQTT_CONNECT_UNAUTHORIZED:
      return "not authorized";
    default:
      return "unknown";
  }
}

}  // namespace

bool MqttService::begin() {
  stateMutex_ = xSemaphoreCreateMutex();
  if (stateMutex_ == nullptr) {
    Serial.println("[MQTT] Failed to create state mutex");
    return false;
  }

  enabled_ = true;
  const BaseType_t created = xTaskCreatePinnedToCore(
      taskEntry, "environment-mqtt", 8192, this, 1, nullptr, 0);
  if (created != pdPASS) {
    enabled_ = false;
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
                              const NetworkSnapshot& network,
                              std::uint64_t uptimeSeconds) {
  if (stateMutex_ == nullptr) {
    return;
  }
  xSemaphoreTake(stateMutex_, portMAX_DELAY);
  state_.sensor = sensor;
  state_.alarm = alarm;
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

  mqttClient_.setServer(app_config::kMqttHost, app_config::kMqttPort);
  mqttClient_.setKeepAlive(30);
  mqttClient_.setSocketTimeout(3);
  if (!mqttClient_.setBufferSize(768)) {
    Serial.println("[MQTT] Failed to allocate 768-byte packet buffer");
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

  char payload[kJsonPayloadSize];
  const std::size_t size =
      serializeJson(document, payload, sizeof(payload));
  if (size == 0) {
    Serial.println("[MQTT] Status JSON serialization failed");
    return false;
  }
  const bool published = mqttClient_.publish(statusTopic_, payload, true);
  if (!published) {
    Serial.println("[MQTT] Status publish failed");
  }
  return published;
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
  document["rssi"] = state.network.wifiRssi;
  document["uptime"] = state.uptimeSeconds;
  document["sampleSeq"] = state.sensor.sampleSequence;

  char payload[kJsonPayloadSize];
  const std::size_t size =
      serializeJson(document, payload, sizeof(payload));
  if (size == 0) {
    Serial.println("[MQTT] Telemetry JSON serialization failed");
    return false;
  }
  const bool published = mqttClient_.publish(telemetryTopic_, payload, false);
  if (!published) {
    Serial.println("[MQTT] Telemetry publish failed");
  }
  return published;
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
  const std::size_t size =
      serializeJson(document, payload, sizeof(payload));
  if (size == 0) {
    Serial.println("[MQTT] Event JSON serialization failed");
    return false;
  }
  const bool published = mqttClient_.publish(eventTopic_, payload, false);
  if (!published) {
    Serial.println("[MQTT] Event publish failed");
  }
  return published;
}

void MqttService::run() {
  configureClient();
  Serial.printf("[MQTT] Background task started; root=%s client=%s\n",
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
        const ServiceState state = stateCopy();
        const std::uint16_t signature = alarmSignature(state.alarm);
        if (signature != lastPublishedAlarmSignature) {
          if (publishAlarmEvent(state)) {
            lastPublishedAlarmSignature = signature;
          }
        }
        if (lastTelemetryMs == 0 ||
            (nowMs - lastTelemetryMs) >=
                app_config::kMqttTelemetryPeriodMs) {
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
        Serial.printf("[MQTT] Connected via %s; publishing retained status\n",
                      networkClient_.remoteIP().toString().c_str());

        const ServiceState state = stateCopy();
        if (!publishStatus(state)) {
          Serial.println("[MQTT] Failed to publish retained online status");
        }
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

