#pragma once

#include <cstdint>

#include "app_types.h"

enum class ControlSource : std::uint8_t {
  kKeypad = 0,
  kMqtt,
  kWeb,
};

enum class RemoteCommandKind : std::uint8_t {
  kSetThreshold = 0,
  kSetMuted,
  kAckAlarm,
  kInvalid,
};

struct RemoteCommand {
  RemoteCommandKind kind = RemoteCommandKind::kInvalid;
  ThresholdField field = ThresholdField::kTemperatureHigh;
  float value = 0.0F;
  bool valueValid = false;
  char command[24] = {};
  char commandId[40] = {};
  char error[32] = {};
};

struct CommandResult {
  bool ok = false;
  ControlSource source = ControlSource::kKeypad;
  bool hasField = false;
  ThresholdField field = ThresholdField::kTemperatureHigh;
  float value = 0.0F;
  char command[24] = {};
  char commandId[40] = {};
  char error[32] = {};
};

