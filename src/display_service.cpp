#include "display_service.h"

#include <Arduino.h>
#include <Fonts/TomThumb.h>
#include <cstdio>

#include "board_pins.h"

namespace {

constexpr char kConditionNames[] = "THL";

void copyConditions(char* output, std::size_t outputSize,
                    std::uint8_t conditions) {
  std::size_t position = 0;
  for (std::uint8_t index = 0; index < 3; ++index) {
    if ((conditions & (1U << index)) != 0 && position + 1 < outputSize) {
      output[position++] = kConditionNames[index];
    }
  }
  if (position == 0 && outputSize > 1) {
    output[position++] = '-';
  }
  output[position] = '\0';
}

void formatUptime(char* output, std::size_t outputSize,
                  std::uint64_t uptimeSeconds) {
  const std::uint32_t days =
      static_cast<std::uint32_t>(uptimeSeconds / 86400ULL);
  const std::uint8_t hours =
      static_cast<std::uint8_t>((uptimeSeconds / 3600ULL) % 24ULL);
  const std::uint8_t minutes =
      static_cast<std::uint8_t>((uptimeSeconds / 60ULL) % 60ULL);
  const std::uint8_t seconds =
      static_cast<std::uint8_t>(uptimeSeconds % 60ULL);
  std::snprintf(output, outputSize, "%lud %02u:%02u:%02u",
                static_cast<unsigned long>(days), hours, minutes, seconds);
}

}  // namespace

bool DisplayService::begin() {
  display_ = std::make_unique<Adafruit_SSD1306>(
      kOledWidth, kOledHeight, &Wire, -1);
  ready_ = display_->begin(SSD1306_SWITCHCAPVCC, kOledAddress);
  if (ready_) {
    display_->clearDisplay();
    display_->setTextColor(SSD1306_WHITE);
    display_->setTextSize(1);
    display_->display();
  }
  return ready_;
}

void DisplayService::header(const char* title) {
  if (!ready_) {
    return;
  }
  // Keep the title bar nine pixels tall; the tenth row remains cleared so it
  // does not show a bright strip along the bottom edge of the header.
  display_->fillRect(0, 0, kOledWidth, 9, SSD1306_WHITE);
  display_->setTextColor(SSD1306_BLACK);
  display_->setCursor(2, 1);
  display_->print(title);
  display_->setTextColor(SSD1306_WHITE);
}

void DisplayService::line(std::uint8_t row, const char* text) {
  if (!ready_) {
    return;
  }
  display_->setCursor(0, static_cast<std::int16_t>(10 + row * 10));
  display_->print(text);
}

void DisplayService::showBootStatus(bool oledReady, bool sensorReady) {
  if (!ready_) {
    return;
  }
  display_->clearDisplay();
  display_->setTextSize(1);
  display_->setTextColor(SSD1306_WHITE);
  display_->setCursor(0, 4);
  display_->println("ENVIRONMENT SENTINEL");
  display_->println("");
  display_->print("OLED:   ");
  display_->println(oledReady ? "OK" : "FAIL");
  display_->print("SHT3x:  ");
  display_->println(sensorReady ? "OK" : "FAIL");
  display_->display();
}

void DisplayService::showLive(const SensorSnapshot& sample,
                              const AlarmSnapshot& alarm,
                              std::uint64_t uptimeSeconds) {
  if (!ready_) {
    return;
  }
  char text[40];
  char conditions[4];
  display_->clearDisplay();
  header("ENV SENTINEL   LIVE");

  if (sample.temperatureValid) {
    std::snprintf(text, sizeof(text), "Temp: %5.1f C", sample.temperatureC);
  } else {
    std::snprintf(text, sizeof(text), "Temp:   -- C");
  }
  line(0, text);

  if (sample.humidityValid) {
    std::snprintf(text, sizeof(text), "Hum:  %5.1f %%", sample.humidityPct);
  } else {
    std::snprintf(text, sizeof(text), "Hum:    -- %%");
  }
  line(1, text);

  if (sample.lightValid) {
    std::snprintf(text, sizeof(text), "Light:%5.1f %% rel",
                  sample.lightPct);
  } else {
    std::snprintf(text, sizeof(text), "Light:  -- %% rel");
  }
  line(2, text);

  copyConditions(conditions, sizeof(conditions), alarm.conditions);
  if (alarm.active) {
    std::snprintf(text, sizeof(text), "Alarm:%s %s%s", conditions,
                  alarm.acknowledged ? "ACK" : "---",
                  alarm.muted ? " MUTE" : "");
  } else {
    std::snprintf(text, sizeof(text), "Alarm: OK%s",
                  alarm.muted ? "  MUTE" : "");
  }
  line(3, text);

  if (!alarm.active) {
    // The default 5x7 font makes this control hint crowded against the right
    // edge. Render the requested wording with the clean 3x5 TomThumb font,
    // centered in the bottom strip and without overlapping the uptime row.
    constexpr char kControlHint[] = "A<  D>  *Mute  +Ack";
    int16_t x1 = 0;
    int16_t y1 = 0;
    uint16_t width = 0;
    uint16_t height = 0;
    display_->setFont(&TomThumb);
    display_->setTextSize(1);
    display_->getTextBounds(kControlHint, 0, 0, &x1, &y1, &width, &height);
    display_->setCursor((kOledWidth - width) / 2 - x1, 63);
    display_->print("A<  D>  ");
    const int16_t starX = display_->getCursorX();
    display_->setCursor(starX, 64);
    display_->print("*");
    const int16_t suffixX = display_->getCursorX();
    display_->setCursor(suffixX, 63);
    display_->print("Mute  +Ack");
    display_->setFont();
  } else {
    char uptime[24];
    formatUptime(uptime, sizeof(uptime), uptimeSeconds);
    std::snprintf(text, sizeof(text), "Up: %s", uptime);
    line(4, text);
  }
  display_->display();
}

void DisplayService::showThresholds(const EngineeringConfig& config,
                                    ThresholdField field, bool editing,
                                    const char* input) {
  if (!ready_) {
    return;
  }
  char text[40];
  const char* names[] = {"Temperature C", "Humidity %", "Light % rel"};
  const float values[] = {config.temperatureHighC, config.humidityHighPct,
                          config.lightHighPct};
  const auto index = static_cast<std::uint8_t>(field);

  display_->clearDisplay();
  header("THRESHOLDS");
  std::snprintf(text, sizeof(text), "Field: %s", names[index]);
  line(0, text);
  std::snprintf(text, sizeof(text), "High: %.1f", values[index]);
  line(1, text);
  if (editing) {
    std::snprintf(text, sizeof(text), "Input: %s_", input);
  } else {
    std::snprintf(text, sizeof(text), "Input: -");
  }
  line(2, text);
  line(3, "B Next   0-9");
  line(4, "* Del  # Save  C Back");
  display_->display();
}

void DisplayService::showAlarm(const AlarmSnapshot& alarm,
                               const EngineeringConfig& config) {
  if (!ready_) {
    return;
  }
  char text[40];
  char conditions[4];
  copyConditions(conditions, sizeof(conditions), alarm.conditions);
  display_->clearDisplay();
  header("ALARM STATUS");
  std::snprintf(text, sizeof(text), "State: %s", alarm.active ? "ACTIVE" : "OK");
  line(0, text);
  std::snprintf(text, sizeof(text), "Source: %s", conditions);
  line(1, text);
  std::snprintf(text, sizeof(text), "Ack:   %s",
                alarm.acknowledged ? "YES" : "NO");
  line(2, text);
  std::snprintf(text, sizeof(text), "Muted: %s", alarm.muted ? "YES" : "NO");
  line(3, text);
  std::snprintf(text, sizeof(text), "T%.0f H%.0f L%.0f",
                config.temperatureHighC, config.humidityHighPct,
                config.lightHighPct);
  line(4, text);
  display_->display();
}

void DisplayService::showNetwork(const NetworkSnapshot& network,
                                 std::uint64_t uptimeSeconds) {
  if (!ready_) {
    return;
  }
  char text[40];
  display_->clearDisplay();
  header("NETWORK");

  const char* wifiState = "DISABLED";
  switch (network.wifiState) {
    case WifiConnectionState::kDisabled:
      wifiState = "DISABLED";
      break;
    case WifiConnectionState::kConnecting:
      wifiState = "CONNECTING";
      break;
    case WifiConnectionState::kConnected:
      wifiState = "CONNECTED";
      break;
    case WifiConnectionState::kWaitingRetry:
      wifiState = "RETRYING";
      break;
  }
  std::snprintf(text, sizeof(text), "WiFi: %s", wifiState);
  line(0, text);

  if (network.hasIpAddress) {
    std::snprintf(text, sizeof(text), "IP: %u.%u.%u.%u",
                  network.ipAddress[0], network.ipAddress[1],
                  network.ipAddress[2], network.ipAddress[3]);
    line(1, text);
    std::snprintf(text, sizeof(text), "RSSI: %d dBm",
                  static_cast<int>(network.wifiRssi));
    line(2, text);
  } else {
    line(1, "IP: --");
    line(2, "RSSI: --");
  }
  line(3, network.mqttEnabled
              ? (network.mqttConnected ? "MQTT: CONNECTED"
                                       : "MQTT: CONNECTING")
              : "MQTT: DISABLED");
  line(4, "WS:   not started");

  // Keep uptime visible during bring-up in the serial log. The OLED network
  // page is reserved for connection state and addresses.
  static_cast<void>(uptimeSeconds);
  display_->display();
}

