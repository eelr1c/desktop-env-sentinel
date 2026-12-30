#include <Arduino.h>
#include <Wire.h>
#include <esp_timer.h>

#include <cmath>
#include <cstdlib>
#include <cstring>

#include "alarm_controller.h"
#include "app_types.h"
#include "board_pins.h"
#include "config_store.h"
#include "display_service.h"
#include "keypad_service.h"
#include "mqtt_service.h"
#include "network_service.h"
#include "sensor_service.h"

namespace {

constexpr std::uint32_t kSamplePeriodMs = 1000;
constexpr std::uint32_t kDisplayPeriodMs = 500;
constexpr std::uint32_t kKeypadPeriodMs = 5;
constexpr std::uint32_t kNetworkPeriodMs = 100;
constexpr std::size_t kMaximumInputLength = 3;

ConfigStore configStore;
DisplayService display;
SensorService sensors;
KeypadService keypad;
AlarmController alarmController;
NetworkService networkService;
MqttService mqttService;

EngineeringConfig config;
SensorSnapshot sampleSnapshot;
DisplayPage currentPage = DisplayPage::kLive;
ThresholdField currentThresholdField = ThresholdField::kTemperatureHigh;
String thresholdInput;
bool thresholdEditing = false;

NetworkSnapshot currentNetworkSnapshot() {
  NetworkSnapshot snapshot = networkService.snapshot();
  snapshot.mqttEnabled = mqttService.enabled();
  snapshot.mqttConnected = mqttService.connected();
  return snapshot;
}

std::uint64_t uptimeSeconds() {
  return static_cast<std::uint64_t>(esp_timer_get_time()) / 1000000ULL;
}

bool keyToDigit(Key key, std::uint8_t& digit) {
  if (key >= Key::k0 && key <= Key::k9) {
    digit = static_cast<std::uint8_t>(key) - static_cast<std::uint8_t>(Key::k0);
    return true;
  }
  return false;
}

bool validThreshold(ThresholdField field, float value) {
  switch (field) {
    case ThresholdField::kTemperatureHigh:
      return value >= 0.0F && value <= 80.0F;
    case ThresholdField::kHumidityHigh:
      return value >= 1.0F && value <= 100.0F;
    case ThresholdField::kLightHigh:
      return value >= 1.0F && value <= 100.0F;
    case ThresholdField::kCount:
      return false;
  }
  return false;
}

bool parseThresholdInput(float& value) {
  if (thresholdInput.isEmpty()) {
    return false;
  }
  char* end = nullptr;
  const float parsed = std::strtof(thresholdInput.c_str(), &end);
  if (end == thresholdInput.c_str() || end == nullptr || *end != '\0' ||
      !std::isfinite(parsed)) {
    return false;
  }
  value = parsed;
  return true;
}

void applyThreshold(ThresholdField field, float value) {
  switch (field) {
    case ThresholdField::kTemperatureHigh:
      config.temperatureHighC = value;
      break;
    case ThresholdField::kHumidityHigh:
      config.humidityHighPct = value;
      break;
    case ThresholdField::kLightHigh:
      config.lightHighPct = value;
      break;
    case ThresholdField::kCount:
      return;
  }
}

void renderCurrentPage() {
  switch (currentPage) {
    case DisplayPage::kLive:
      display.showLive(sampleSnapshot, alarmController.snapshot(),
                       uptimeSeconds());
      break;
    case DisplayPage::kThresholds:
      display.showThresholds(config, currentThresholdField, thresholdEditing,
                             thresholdInput.c_str());
      break;
    case DisplayPage::kAlarm:
      display.showAlarm(alarmController.snapshot(), config);
      break;
    case DisplayPage::kNetwork:
      display.showNetwork(currentNetworkSnapshot(), uptimeSeconds());
      break;
    case DisplayPage::kCount:
      break;
  }
}

void updateAlarm(std::uint32_t nowMs) {
  const AlarmSnapshot alarm =
      alarmController.update(sampleSnapshot, config, nowMs);
  static bool lastRequestedOutput = false;
  if (alarm.buzzerOutput != lastRequestedOutput) {
    lastRequestedOutput = alarm.buzzerOutput;
    Serial.printf("[BUZZER] requested=%s\n",
                  alarm.buzzerOutput ? "ON" : "OFF");
  }
#if defined(APP_SAFE_NO_BUZZER)
  // Hardware bring-up build: keep the S8050 stage off while validating the
  // sensors, display and keypad. The normal environment restores buzzer output.
  digitalWrite(pins::kBuzzerDrive, LOW);
#else
  digitalWrite(pins::kBuzzerDrive, alarm.buzzerOutput ? HIGH : LOW);
#endif
}

void saveConfig() {
  if (!configStore.save(config)) {
    Serial.println("WARN: failed to save configuration to NVS");
  }
}

void leaveThresholdEditor() {
  thresholdEditing = false;
  thresholdInput = "";
}

void changePage(int direction) {
  const auto page = static_cast<std::uint8_t>(currentPage);
  const auto count = static_cast<std::uint8_t>(DisplayPage::kCount);
  const auto next =
      (page + count + static_cast<std::uint8_t>(direction)) % count;
  currentPage = static_cast<DisplayPage>(next);
  leaveThresholdEditor();
}

void handleThresholdKey(Key key, std::uint32_t nowMs) {
  std::uint8_t digit = 0;
  if (keyToDigit(key, digit)) {
    if (!thresholdEditing) {
      thresholdInput = "";
      thresholdEditing = true;
    }
    if (thresholdInput.length() < kMaximumInputLength) {
      thresholdInput += static_cast<char>('0' + digit);
    }
    return;
  }

  switch (key) {
    case Key::kB: {
      const auto next =
          (static_cast<std::uint8_t>(currentThresholdField) + 1U) %
          static_cast<std::uint8_t>(ThresholdField::kCount);
      currentThresholdField = static_cast<ThresholdField>(next);
      leaveThresholdEditor();
      break;
    }
    case Key::kC:
      leaveThresholdEditor();
      break;
    case Key::kStar:
      if (thresholdEditing && !thresholdInput.isEmpty()) {
        thresholdInput.remove(thresholdInput.length() - 1U);
      } else {
        leaveThresholdEditor();
      }
      break;
    case Key::kHash: {
      float value = 0.0F;
      if (parseThresholdInput(value) &&
          validThreshold(currentThresholdField, value)) {
        applyThreshold(currentThresholdField, value);
        leaveThresholdEditor();
        saveConfig();
        updateAlarm(nowMs);
        Serial.printf("Threshold saved: field=%u value=%.1f\n",
                      static_cast<unsigned>(currentThresholdField), value);
      } else {
        Serial.println("WARN: invalid threshold input");
      }
      break;
    }
    default:
      break;
  }
}

void handleGlobalActionKey(Key key, std::uint32_t nowMs) {
  if (key == Key::kStar && currentPage != DisplayPage::kThresholds) {
    config.muted = !config.muted;
    alarmController.setMuted(config.muted, nowMs);
    saveConfig();
    Serial.printf("Mute: %s\n", config.muted ? "ON" : "OFF");
  } else if (key == Key::kHash && currentPage != DisplayPage::kThresholds) {
    alarmController.acknowledge(nowMs);
    if (alarmController.snapshot().active) {
      Serial.println("Alarm acknowledged");
    }
  }
  updateAlarm(nowMs);
}

void handleKey(Key key, std::uint32_t nowMs) {
  const char* keyName = "?";
  switch (key) {
    case Key::k0: keyName = "0"; break;
    case Key::k1: keyName = "1"; break;
    case Key::k2: keyName = "2"; break;
    case Key::k3: keyName = "3"; break;
    case Key::k4: keyName = "4"; break;
    case Key::k5: keyName = "5"; break;
    case Key::k6: keyName = "6"; break;
    case Key::k7: keyName = "7"; break;
    case Key::k8: keyName = "8"; break;
    case Key::k9: keyName = "9"; break;
    case Key::kA: keyName = "A"; break;
    case Key::kB: keyName = "B"; break;
    case Key::kC: keyName = "C"; break;
    case Key::kD: keyName = "D"; break;
    case Key::kStar: keyName = "*"; break;
    case Key::kHash: keyName = "#"; break;
    case Key::kNone: return;
  }
  Serial.printf("[KEY] %s\n", keyName);

  if (key == Key::kA) {
    changePage(-1);
    renderCurrentPage();
    return;
  }
  if (key == Key::kD) {
    changePage(1);
    renderCurrentPage();
    return;
  }

  if (currentPage == DisplayPage::kThresholds) {
    handleThresholdKey(key, nowMs);
  } else {
    handleGlobalActionKey(key, nowMs);
  }
  renderCurrentPage();
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(150);
  Serial.println();
  Serial.println("Desktop Environment Sentinel booting");

  // Keep the NPN stage off before and during GPIO configuration.
  digitalWrite(pins::kBuzzerDrive, LOW);
  pinMode(pins::kBuzzerDrive, OUTPUT);
  digitalWrite(pins::kBuzzerDrive, LOW);

  Wire.begin(pins::kI2cSda, pins::kI2cScl);

  const bool configReady = configStore.begin();
  config = configStore.load();
  Serial.printf(
      "Config: tempHigh=%.1f humHigh=%.1f lightHigh=%.1f muted=%s\n",
      config.temperatureHighC, config.humidityHighPct, config.lightHighPct,
      config.muted ? "true" : "false");
  if (!configReady) {
    Serial.println("WARN: NVS unavailable; running with defaults");
  } else {
    configStore.save(config);
  }
  alarmController.begin(config.muted);

  keypad.begin();
  networkService.begin(millis());
  const bool oledReady = display.begin();
  const bool sensorReady = sensors.begin();
  mqttService.begin();
  display.showBootStatus(oledReady, sensorReady);

  Serial.printf("OLED=%s SHT3x=%s NVS=%s\n", oledReady ? "OK" : "FAIL",
                sensorReady ? "OK" : "FAIL", configReady ? "OK" : "FAIL");
  delay(800);
  renderCurrentPage();
}

void loop() {
  static std::uint32_t lastSampleMs = 0;
  static std::uint32_t lastDisplayMs = 0;
  static std::uint32_t lastKeypadMs = 0;
  static std::uint32_t lastNetworkMs = 0;
  const std::uint32_t nowMs = millis();

  if ((nowMs - lastKeypadMs) >= kKeypadPeriodMs) {
    lastKeypadMs = nowMs;
    const Key key = keypad.update(nowMs);
    if (key != Key::kNone) {
      handleKey(key, nowMs);
      lastDisplayMs = nowMs;
    }
  }

  if ((nowMs - lastNetworkMs) >= kNetworkPeriodMs) {
    lastNetworkMs = nowMs;
    if (networkService.update(nowMs)) {
      lastDisplayMs = nowMs - kDisplayPeriodMs;
    }
  }

  mqttService.updateState(sampleSnapshot, alarmController.snapshot(),
                          currentNetworkSnapshot(), uptimeSeconds());

  if ((nowMs - lastSampleMs) >= kSamplePeriodMs) {
    lastSampleMs = nowMs;
    sampleSnapshot = sensors.sample();
    updateAlarm(nowMs);
    const NetworkSnapshot network = currentNetworkSnapshot();
    Serial.printf(
                  "sample=%lu temp=%.2f hum=%.2f light=%.1f alarm=%u "
                  "wifi=%u mqtt=%u ip=%u.%u.%u.%u\n",
                  static_cast<unsigned long>(sampleSnapshot.sampleSequence),
                  sampleSnapshot.temperatureC, sampleSnapshot.humidityPct,
                  sampleSnapshot.lightPct,
                  static_cast<unsigned>(alarmController.snapshot().active),
                  static_cast<unsigned>(network.wifiState),
                  static_cast<unsigned>(network.mqttConnected),
                  network.ipAddress[0], network.ipAddress[1],
                  network.ipAddress[2], network.ipAddress[3]);
  }

  if ((nowMs - lastDisplayMs) >= kDisplayPeriodMs) {
    lastDisplayMs = nowMs;
    renderCurrentPage();
  }
}

