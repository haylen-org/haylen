#pragma once

#include <cstdint>

namespace marble {

// What just happened on a course, with how hard a hit was, from 0 to 1.
struct CourseEvent {
    enum class Kind : std::uint8_t {
        CoinTaken,
        Bumped,
        Landed,
        CheckpointPassed,
        Fallen,
        Finished,
    };

    Kind kind = Kind::CoinTaken;
    float strength = 1.0F;
};

} // namespace marble
