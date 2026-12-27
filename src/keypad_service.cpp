#include "keypad_service.h"

#include <Arduino.h>

#include "board_pins.h"

namespace {

constexpr std::uint32_t kDebounceMs = 25;

constexpr Key kKeyMap[4][4] = {
    {Key::k1, Key::k2, Key::k3, Key::kA},
    {Key::k4, Key::k5, Key::k6, Key::kB},
    {Key::k7, Key::k8, Key::k9, Key::kC},
    {Key::kStar, Key::k0, Key::kHash, Key::kD},
};

}  // namespace

void KeypadService::begin() {
  for (const std::uint8_t column : pins::kKeypadColumns) {
    pinMode(column, INPUT);
  }
  for (const std::uint8_t row : pins::kKeypadRows) {
    pinMode(row, INPUT_PULLUP);
  }
}

Key KeypadService::keyAt(std::uint8_t row, std::uint8_t column) {
  return kKeyMap[row][column];
}

Key KeypadService::scanRaw() {
  // Only one column is driven low at a time. Other columns remain
  // high-impedance, which prevents a short when several keys are pressed.
  for (std::uint8_t column = 0; column < 4; ++column) {
    pinMode(pins::kKeypadColumns[column], INPUT);
  }

  for (std::uint8_t column = 0; column < 4; ++column) {
    const std::uint8_t columnPin = pins::kKeypadColumns[column];
    digitalWrite(columnPin, LOW);
    pinMode(columnPin, OUTPUT);
    delayMicroseconds(20);

    for (std::uint8_t row = 0; row < 4; ++row) {
      if (digitalRead(pins::kKeypadRows[row]) == LOW) {
        pinMode(columnPin, INPUT);
        return keyAt(row, column);
      }
    }
    pinMode(columnPin, INPUT);
  }
  return Key::kNone;
}

Key KeypadService::update(std::uint32_t nowMs) {
  const Key raw = scanRaw();
  if (raw != candidate_) {
    candidate_ = raw;
    candidateSinceMs_ = nowMs;
    return Key::kNone;
  }

  if ((nowMs - candidateSinceMs_) < kDebounceMs) {
    return Key::kNone;
  }

  if (candidate_ == Key::kNone) {
    pressReported_ = false;
    return Key::kNone;
  }

  if (!pressReported_) {
    pressReported_ = true;
    reported_ = candidate_;
    return reported_;
  }
  return Key::kNone;
}

