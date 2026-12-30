#pragma once

#include <cstddef>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/debug/StatisticsClient.hpp"
#include "haylen/debug/StatisticsProvider.hpp"
#include "haylen/debug/Stats.hpp"

namespace haylen::core {

class Engine;

} // namespace haylen::core

namespace haylen::debug {

class DebugPlugin;

// The provider of `haylen.debug.Statistics`, which hands a plugin of any language the statistics of the engine as a list of numbers, each named by its path in the table of `debug.stats`. It keeps the snapshot and the list between the calls, so a plugin that reads them often allocates nothing once they grew.
class StatisticsService final : public StatisticsProvider {
  public:
    explicit StatisticsService(DebugPlugin& target) noexcept : plugin(target) {}

    void start(core::Engine& engine) noexcept {
        running = &engine;
    }

    void read(HaylenSink values) override;

  private:
    struct Entry {
        std::string name;
        double number = 0.0;
        StatisticsClient::Unit unit = StatisticsClient::Unit::Count;
    };

    void add(std::initializer_list<std::string_view> path, double number, StatisticsClient::Unit unit = StatisticsClient::Unit::Count);
    void addFrames();
    void addMemory();
    void addCounts();
    void addNamed();

    DebugPlugin& plugin;
    core::Engine* running = nullptr;
    Stats stats;

    // The numbers of the last read, whose entries past `used` keep their room for a longer list.
    std::vector<Entry> entries;
    std::size_t used = 0;
};

} // namespace haylen::debug
