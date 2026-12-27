#include "network_service.h"

#include <Arduino.h>
#include <WiFi.h>

#include <cstring>

#include "app_config.h"

void NetworkService::begin(std::uint32_t nowMs) {
  WiFi.mode(WIFI_STA);
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);

  if (app_config::kWifiSsid[0] == '\0') {
    state_ = WifiConnectionState::kDisabled;
    Serial.println("[WiFi] Disabled: APP_WIFI_SSID is empty");
    return;
  }

  retryDelayMs_ = app_config::kWifiInitialRetryMs;
  startWifiAttempt(nowMs);
}

void NetworkService::startWifiAttempt(std::uint32_t nowMs) {
  ++attemptCount_;
  attemptStartedMs_ = nowMs;
  state_ = WifiConnectionState::kConnecting;

  WiFi.disconnect(false, false);
  WiFi.begin(app_config::kWifiSsid, app_config::kWifiPassword);
  Serial.printf("[WiFi] Connecting to %s (attempt %lu)\n",
                app_config::kWifiSsid,
                static_cast<unsigned long>(attemptCount_));
}

void NetworkService::scheduleRetry(std::uint32_t nowMs) {
  nextAttemptMs_ = nowMs + retryDelayMs_;
  state_ = WifiConnectionState::kWaitingRetry;
  retryDelayMs_ =
      (retryDelayMs_ * 2U < app_config::kWifiMaximumRetryMs)
          ? retryDelayMs_ * 2U
          : app_config::kWifiMaximumRetryMs;
}

bool NetworkService::update(std::uint32_t nowMs) {
  if (state_ == WifiConnectionState::kDisabled) {
    return false;
  }

  const bool connected = WiFi.status() == WL_CONNECTED;

  if (state_ == WifiConnectionState::kConnected) {
    if (connected) {
      return false;
    }
    Serial.println("[WiFi] Connection lost; sampling and alarm stay active");
    retryDelayMs_ = app_config::kWifiInitialRetryMs;
    scheduleRetry(nowMs);
    return true;
  }

  if (state_ == WifiConnectionState::kConnecting) {
    if (connected) {
      const IPAddress ip = WiFi.localIP();
      retryDelayMs_ = app_config::kWifiInitialRetryMs;
      state_ = WifiConnectionState::kConnected;
      Serial.printf("[WiFi] Connected: IP=%s RSSI=%d dBm\n",
                    ip.toString().c_str(), static_cast<int>(WiFi.RSSI()));
      return true;
    }

    if ((nowMs - attemptStartedMs_) >= app_config::kWifiAttemptTimeoutMs) {
      WiFi.disconnect(false, false);
      Serial.printf("[WiFi] Attempt timed out (status=%d); retry in %lu ms\n",
                    static_cast<int>(WiFi.status()),
                    static_cast<unsigned long>(retryDelayMs_));
      scheduleRetry(nowMs);
      return true;
    }
    return false;
  }

  if (static_cast<std::int32_t>(nowMs - nextAttemptMs_) >= 0) {
    startWifiAttempt(nowMs);
    return true;
  }
  return false;
}

NetworkSnapshot NetworkService::snapshot() const {
  NetworkSnapshot snapshot;
  snapshot.wifiState = state_;
  snapshot.wifiAttemptCount = attemptCount_;

  if (state_ == WifiConnectionState::kConnected) {
    const IPAddress ip = WiFi.localIP();
    snapshot.hasIpAddress = true;
    snapshot.ipAddress[0] = ip[0];
    snapshot.ipAddress[1] = ip[1];
    snapshot.ipAddress[2] = ip[2];
    snapshot.ipAddress[3] = ip[3];
    snapshot.wifiRssi = static_cast<std::int8_t>(WiFi.RSSI());
  }
  return snapshot;
}

