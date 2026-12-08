// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `eb9b7f703e782179fc16a6facae40f87ad092cb6d783c0a9a91be949efbc0529`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::core {

// The client of the service `haylen.core.Profiler`, which calls the table of its provider. The profiler of the frame thread, whose zones the statistics of the engine show and whose sinks receive every zone that closes, such as a profiler of a plugin that sends them to a tool.
class ProfilerClient final {
  public:
    // A zone that closed.
    struct Zone {
        std::string_view name{};
        std::uint32_t depth{};
        double start{};
        double seconds{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreProfilerZone toC(const Zone& value) noexcept {
            HaylenCoreProfilerZone result{};
            result.header.type = HAYLEN_CORE_PROFILER_ZONE_TYPE;
            result.header.next = value.next;
            result.name = core::ContractValues::toC(value.name);
            result.depth = value.depth;
            result.start = value.start;
            result.seconds = value.seconds;
            return result;
        }
        [[nodiscard]] static Zone fromC(const HaylenCoreProfilerZone& value) noexcept {
            Zone result;
            result.name = core::ContractValues::fromC(value.name);
            result.depth = value.depth;
            result.start = value.start;
            result.seconds = value.seconds;
            result.next = value.header.next;
            return result;
        }
    };

    // How a sink receives the zones.
    struct SinkOptions {
        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreProfilerSinkOptions toC(const SinkOptions& value) noexcept {
            HaylenCoreProfilerSinkOptions result{};
            result.header.type = HAYLEN_CORE_PROFILER_SINK_OPTIONS_TYPE;
            result.header.next = value.next;
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static SinkOptions fromC(const HaylenCoreProfilerSinkOptions& value) noexcept {
            SinkOptions result;
            result.owner = value.owner;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.Profiler";

    ProfilerClient() = default;
    explicit ProfilerClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreProfilerTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void beginZone(std::string_view name) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->beginZone(self, core::ContractValues::toC(name), failure.getError());
        failure.check(code, kName, "beginZone");
    }

    void endZone() const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->endZone(self, failure.getError());
        failure.check(code, kName, "endZone");
    }

    void addSink(HaylenCallback sink, const ProfilerClient::SinkOptions& options) const {
        const HaylenCoreProfilerSinkOptions optionsValue = ProfilerClient::SinkOptions::toC(options);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->addSink(self, sink, &optionsValue, failure.getError());
        failure.check(code, kName, "addSink");
    }

  private:
    const HaylenCoreProfilerTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
