#pragma once

namespace haylen::debug {

class Counters;

// A part of the engine that counts what it did in the last frame it finished, such as the frame composer and every renderer, whose counters the statistics of the engine show.
class StatsSource {
  public:
    StatsSource() = default;
    virtual ~StatsSource() = default;

    StatsSource(const StatsSource&) = delete;
    StatsSource& operator=(const StatsSource&) = delete;

    // Adds the counters of the last frame the source finished, every one of them even at 0, so a reader always finds the same names.
    virtual void reportStats(Counters& counters) const = 0;
};

} // namespace haylen::debug
