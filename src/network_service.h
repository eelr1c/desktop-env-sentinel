#pragma once

#include <cstdint>

#include "app_types.h"

class NetworkService {
 public:
  void begin(std::uint32_t nowMs);
  bool update(std::uint32_t nowMs);
  NetworkSnapshot snapshot() const;

 private:
  void startWifiAttempt(std::uint32_t nowMs);
  void scheduleRetry(std::uint32_t nowMs);

  WifiConnectionState state_ = WifiConnectionState::kDisabled;
  std::uint32_t attemptStartedMs_ = 0;
  std::uint32_t nextAttemptMs_ = 0;
  std::uint32_t retryDelayMs_ = 0;
  std::uint32_t attemptCount_ = 0;
};

