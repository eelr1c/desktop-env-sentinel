#pragma once

#include <cstdint>

#if __has_include("app_config.local.h")
#include "app_config.local.h"
#endif

#ifndef APP_WIFI_SSID
#define APP_WIFI_SSID ""
#endif

#ifndef APP_WIFI_PASSWORD
#define APP_WIFI_PASSWORD ""
#endif

namespace app_config {

inline constexpr char kWifiSsid[] = APP_WIFI_SSID;
inline constexpr char kWifiPassword[] = APP_WIFI_PASSWORD;

inline constexpr std::uint32_t kWifiAttemptTimeoutMs = 15000;
inline constexpr std::uint32_t kWifiInitialRetryMs = 5000;
inline constexpr std::uint32_t kWifiMaximumRetryMs = 30000;

// Public development broker. The development network blocks unencrypted port
// 1883, so this build uses MQTT over TLS with certificate verification.
// Move to a private authenticated broker before treating data as sensitive.
inline constexpr char kMqttHost[] = "broker.emqx.io";
inline constexpr std::uint16_t kMqttPort = 8883;
inline constexpr char kMqttTopicRoot[] =
    "learn/desktop-env-sentinel-01a2b1f1";
inline constexpr char kMqttDeviceId[] = "env-sentinel-01a2b1f1";

inline constexpr std::uint32_t kMqttTelemetryPeriodMs = 5000;
inline constexpr std::uint32_t kMqttInitialRetryMs = 1000;
inline constexpr std::uint32_t kMqttMaximumRetryMs = 30000;

}  // namespace app_config

