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

}  // namespace app_config

