#pragma once

#include <cstdint>

namespace pins {

// Shared I2C bus for the SSD1306 OLED and SHT3x sensor.
constexpr std::uint8_t kI2cSda = 21;
constexpr std::uint8_t kI2cScl = 22;

// 4x4 matrix keypad. Columns are driven low one at a time while scanning.
constexpr std::uint8_t kKeypadColumns[4] = {13, 14, 25, 26};
constexpr std::uint8_t kKeypadRows[4] = {4, 27, 32, 33};

// Analog-light module AO. GPIO34 is input-only and belongs to ADC1.
constexpr std::uint8_t kLightAnalog = 34;

// Active-high GPIO signal drives the S8050, which pulls the buzzer input low.
constexpr std::uint8_t kBuzzerDrive = 17;

}  // namespace pins

constexpr std::uint8_t kOledAddress = 0x3C;
constexpr std::uint8_t kSht3xAddress = 0x44;
constexpr std::uint16_t kOledWidth = 128;
constexpr std::uint16_t kOledHeight = 64;

