// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `4bf44f380a8c451f13815dfc15aa31d3b0ff9b9ed33a9536ae9748caa4ef064a`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::input {

// The client of the service `haylen.input.Recordings`, which calls the table of its provider. The input of a run on every fixed step, which plugins record and bring back, such as the replays of a match: one number for each player on each step, whose bit `n` is the button `n` of the recording, with data of the app and an optional hash of its state on each step that tells where a replay goes another way. The function `readStepButtons` of `haylen.input.ActionMaps` reads such a number from a map, and `haylen.input.Playbacks` hands the steps back.
class RecordingsClient final {
  public:
    // What a new recording keeps.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_RECORDINGS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Recordings.Options";

        std::span<const HaylenString> buttons{};
        std::uint32_t players{};
        std::string_view data{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputRecordingsOptions toC(const Options& value) noexcept {
            HaylenInputRecordingsOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.buttons = value.buttons.data();
            result.buttonsCount = value.buttons.size();
            result.players = value.players;
            result.data = haylen::core::ContractValues::toC(value.data);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenInputRecordingsOptions& value) noexcept {
            Options result;
            result.buttons = value.buttonsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.buttons, value.buttonsCount);
            result.players = value.players;
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.next = value.header.next;
            return result;
        }
    };

    // What closes a step.
    struct Step {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_RECORDINGS_STEP_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Recordings.Step";

        bool hashed{};
        std::uint32_t hash{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputRecordingsStep toC(const Step& value) noexcept {
            HaylenInputRecordingsStep result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.hashed = value.hashed;
            result.hash = value.hash;
            return result;
        }
        [[nodiscard]] static Step fromC(const HaylenInputRecordingsStep& value) noexcept {
            Step result;
            result.hashed = value.hashed;
            result.hash = value.hash;
            result.next = value.header.next;
            return result;
        }
    };

    // What a recording holds.
    struct Description {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_RECORDINGS_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Recordings.Description";

        std::uint32_t players{};
        std::uint32_t buttons{};
        std::uint32_t steps{};
        std::string_view data{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputRecordingsDescription toC(const Description& value) noexcept {
            HaylenInputRecordingsDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.players = value.players;
            result.buttons = value.buttons;
            result.steps = value.steps;
            result.data = haylen::core::ContractValues::toC(value.data);
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenInputRecordingsDescription& value) noexcept {
            Description result;
            result.players = value.players;
            result.buttons = value.buttons;
            result.steps = value.steps;
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.next = value.header.next;
            return result;
        }
    };

    // One button of a recording.
    struct Button {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_RECORDINGS_BUTTON_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Recordings.Button";

        std::string_view name{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputRecordingsButton toC(const Button& value) noexcept {
            HaylenInputRecordingsButton result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            return result;
        }
        [[nodiscard]] static Button fromC(const HaylenInputRecordingsButton& value) noexcept {
            Button result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.input.Recordings";

    RecordingsClient() = default;
    explicit RecordingsClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputRecordingsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const RecordingsClient::Options& options) const {
        const HaylenInputRecordingsOptions optionsValue = RecordingsClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    [[nodiscard]] HaylenHandle decode(std::span<const std::byte> bytes, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->decode(self, haylen::core::ContractValues::toC(bytes), owner, &result, failure.getError());
        failure.check(code, kName, "decode");
        return result;
    }

    void release(HaylenHandle recording) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, recording, failure.getError());
        failure.check(code, kName, "release");
    }

    [[nodiscard]] RecordingsClient::Description describe(HaylenHandle recording) const {
        HaylenInputRecordingsDescription result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->describe(self, recording, &result, failure.getError());
        failure.check(code, kName, "describe");
        return RecordingsClient::Description::fromC(result);
    }

    void getButtons(HaylenHandle recording, HaylenSink buttons) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getButtons(self, recording, buttons, failure.getError());
        failure.check(code, kName, "getButtons");
    }

    void write(HaylenHandle recording, std::uint32_t player, std::uint32_t buttons) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->write(self, recording, player, buttons, failure.getError());
        failure.check(code, kName, "write");
    }

    void advance(HaylenHandle recording, const RecordingsClient::Step& step) const {
        const HaylenInputRecordingsStep stepValue = RecordingsClient::Step::toC(step);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->advance(self, recording, &stepValue, failure.getError());
        failure.check(code, kName, "advance");
    }

    [[nodiscard]] std::span<const std::byte> encode(HaylenHandle recording) const {
        HaylenBytes result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->encode(self, recording, &result, failure.getError());
        failure.check(code, kName, "encode");
        return haylen::core::ContractValues::fromC(result);
    }

  private:
    const HaylenInputRecordingsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
