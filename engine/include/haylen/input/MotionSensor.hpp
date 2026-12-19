#pragma once

#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::input {

// A motion sensor of a gamepad: the accelerometer, the gyroscope, or the attitude that the system fuses from them.
enum class MotionSensor : std::uint8_t {
    Accelerometer,
    Gyroscope,
    Attitude,
};

} // namespace haylen::input

namespace haylen::core {

template <> struct EnumNames<haylen::input::MotionSensor> : EnumTable<haylen::input::MotionSensor> {
    static constexpr std::array<Entry, 3> kNames{{{"accelerometer", Value::Accelerometer}, {"gyroscope", Value::Gyroscope}, {"attitude", Value::Attitude}}};
};

} // namespace haylen::core
