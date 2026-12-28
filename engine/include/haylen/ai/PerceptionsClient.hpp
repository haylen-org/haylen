// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `4a7f582a92148f24243a07ad31314f83d555f2b252b6358428ed1419fe537e69`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/ai/PerceptionChange.hpp"
#include "haylen/ai/Sense.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::ai {

// The client of the service `haylen.ai.Perceptions`, which calls the table of its provider. The perceptions of the agents of plugins, each kept until it is released or its owner ends. Each one remembers a record for each target that its senses perceived and forgets a target once it goes unsensed for `forgetAfter` seconds, and each update turns what happened since the update before into events in a fixed order.
class PerceptionsClient final {
  public:
    // How a perception remembers.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_AI_PERCEPTIONS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ai.Perceptions.Options";

        float forgetAfter{};
        std::uint32_t maxRecords{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAiPerceptionsOptions toC(const Options& value) noexcept {
            HaylenAiPerceptionsOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.forgetAfter = value.forgetAfter;
            result.maxRecords = value.maxRecords;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenAiPerceptionsOptions& value) noexcept {
            Options result;
            result.forgetAfter = value.forgetAfter;
            result.maxRecords = value.maxRecords;
            result.next = value.header.next;
            return result;
        }
    };

    // What a sense found.
    struct Stimulus {
        static constexpr std::uint64_t kType = HAYLEN_AI_PERCEPTIONS_STIMULUS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ai.Perceptions.Stimulus";

        std::uint64_t target{};
        Sense sense{};
        std::uint64_t team{};
        haylen::math::Vec3 position{};
        float strength{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAiPerceptionsStimulus toC(const Stimulus& value) noexcept {
            HaylenAiPerceptionsStimulus result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.target = value.target;
            result.sense = static_cast<std::uint32_t>(value.sense);
            result.team = value.team;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.strength = value.strength;
            return result;
        }
        [[nodiscard]] static Stimulus fromC(const HaylenAiPerceptionsStimulus& value) noexcept {
            Stimulus result;
            result.target = value.target;
            result.sense = static_cast<Sense>(value.sense);
            result.team = value.team;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.strength = value.strength;
            result.next = value.header.next;
            return result;
        }
    };

    // What a perception knows of a target.
    struct Record {
        static constexpr std::uint64_t kType = HAYLEN_AI_PERCEPTIONS_RECORD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ai.Perceptions.Record";

        std::uint64_t target{};
        Sense sense{};
        std::uint64_t team{};
        haylen::math::Vec3 position{};
        float strength{};
        double time{};
        bool sensed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAiPerceptionsRecord toC(const Record& value) noexcept {
            HaylenAiPerceptionsRecord result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.target = value.target;
            result.sense = static_cast<std::uint32_t>(value.sense);
            result.team = value.team;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.strength = value.strength;
            result.time = value.time;
            result.sensed = value.sensed;
            return result;
        }
        [[nodiscard]] static Record fromC(const HaylenAiPerceptionsRecord& value) noexcept {
            Record result;
            result.target = value.target;
            result.sense = static_cast<Sense>(value.sense);
            result.team = value.team;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.strength = value.strength;
            result.time = value.time;
            result.sensed = value.sensed;
            result.next = value.header.next;
            return result;
        }
    };

    // A change of a target in the last update, with its record as it was.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_AI_PERCEPTIONS_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ai.Perceptions.Event";

        PerceptionChange change{};
        PerceptionsClient::Record record{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAiPerceptionsEvent toC(const Event& value) noexcept {
            HaylenAiPerceptionsEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.change = static_cast<std::uint32_t>(value.change);
            result.record = PerceptionsClient::Record::toC(value.record);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenAiPerceptionsEvent& value) noexcept {
            Event result;
            result.change = static_cast<PerceptionChange>(value.change);
            result.record = PerceptionsClient::Record::fromC(value.record);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ai.Perceptions";

    PerceptionsClient() = default;
    explicit PerceptionsClient(HaylenObject object) noexcept : table(static_cast<const HaylenAiPerceptionsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const PerceptionsClient::Options& options) const {
        const HaylenAiPerceptionsOptions optionsValue = PerceptionsClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void release(HaylenHandle perception) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, perception, failure.getError());
        failure.check(code, kName, "release");
    }

    void report(HaylenHandle perception, const PerceptionsClient::Stimulus& stimulus) const {
        const HaylenAiPerceptionsStimulus stimulusValue = PerceptionsClient::Stimulus::toC(stimulus);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->report(self, perception, &stimulusValue, failure.getError());
        failure.check(code, kName, "report");
    }

    void update(HaylenHandle perception, float seconds, HaylenSink events) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, perception, seconds, events, failure.getError());
        failure.check(code, kName, "update");
    }

    void getRecords(HaylenHandle perception, HaylenSink records) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getRecords(self, perception, records, failure.getError());
        failure.check(code, kName, "getRecords");
    }

    [[nodiscard]] bool forget(HaylenHandle perception, std::uint64_t target) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->forget(self, perception, target, &result, failure.getError());
        failure.check(code, kName, "forget");
        return result;
    }

    void shiftOrigin(HaylenHandle perception, haylen::math::DVec3 offset) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->shiftOrigin(self, perception, haylen::core::ContractValues::toC(offset), failure.getError());
        failure.check(code, kName, "shiftOrigin");
    }

  private:
    const HaylenAiPerceptionsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ai
