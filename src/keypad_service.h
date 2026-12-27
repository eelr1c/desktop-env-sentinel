#pragma once

#include <cstdint>

enum class Key : std::uint8_t {
  kNone,
  k0,
  k1,
  k2,
  k3,
  k4,
  k5,
  k6,
  k7,
  k8,
  k9,
  kA,
  kB,
  kC,
  kD,
  kStar,
  kHash,
};

class KeypadService {
 public:
  void begin();
  Key update(std::uint32_t nowMs);

 private:
  static Key scanRaw();
  static Key keyAt(std::uint8_t row, std::uint8_t column);

  Key candidate_ = Key::kNone;
  Key reported_ = Key::kNone;
  std::uint32_t candidateSinceMs_ = 0;
  bool pressReported_ = false;
};

