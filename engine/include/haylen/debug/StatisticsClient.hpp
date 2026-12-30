// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `b6dd582fdb2171958586efc05496795a9d980bd9ec4c1109ae3845f7b6801532`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenDebug.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::debug {

// The client of the service `haylen.debug.Statistics`, which calls the table of its provider. The statistics of the engine, the numbers that the statistics window shows and that `debug.stats` hands scripts, such as the draw calls, the memory of the GPU and the slowest frames, which a plugin that follows the performance on the devices of the players reads when it needs them.
class StatisticsClient final {
  public:
    // What the number of a value counts.
    enum class Unit : std::uint32_t {
        Count,
        Seconds,
        Bytes,
        FramesPerSecond,
        Flag,
    };

    // One number of the statistics.
    struct Value {
        static constexpr std::uint64_t kType = HAYLEN_DEBUG_STATISTICS_VALUE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.debug.Statistics.Value";

        std::string_view name{};
        double number{};
        StatisticsClient::Unit unit{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenDebugStatisticsValue toC(const Value& value) noexcept {
            HaylenDebugStatisticsValue result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.number = value.number;
            result.unit = static_cast<std::uint32_t>(value.unit);
            return result;
        }
        [[nodiscard]] static Value fromC(const HaylenDebugStatisticsValue& value) noexcept {
            Value result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.number = value.number;
            result.unit = static_cast<StatisticsClient::Unit>(value.unit);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.debug.Statistics";

    StatisticsClient() = default;
    explicit StatisticsClient(HaylenObject object) noexcept : table(static_cast<const HaylenDebugStatisticsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void read(HaylenSink values) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->read(self, values, failure.getError());
        failure.check(code, kName, "read");
    }

  private:
    const HaylenDebugStatisticsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::debug

namespace haylen::core {

template <> struct EnumNames<haylen::debug::StatisticsClient::Unit> : EnumTable<haylen::debug::StatisticsClient::Unit> {
    static constexpr std::array<Entry, 5> kNames{{{"count", Value::Count}, {"seconds", Value::Seconds}, {"bytes", Value::Bytes}, {"framesPerSecond", Value::FramesPerSecond}, {"flag", Value::Flag}}};
};

} // namespace haylen::core
