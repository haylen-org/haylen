// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `54640ee146f1238569532ca312bd6035dd4e9ee1809c577efab30d4d7bf2c238`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/input/TouchPhase.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::input {

// The client of the interface `haylen.input.Recognizer`, which calls the table of its provider. A recognizer of gestures that a plugin implements, which reads the fingers and the mouse of each frame and emits the gestures it recognizes through `haylen.input.Recognizers`.
class RecognizerClient final {
  public:
    // A finger on the screen.
    struct Finger {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_RECOGNIZER_FINGER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Recognizer.Finger";

        std::uint64_t id{};
        haylen::math::Vec2 position{};
        haylen::math::Vec2 start{};
        TouchPhase phase{};
        float duration{};
        float travel{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputRecognizerFinger toC(const Finger& value) noexcept {
            HaylenInputRecognizerFinger result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = value.id;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.start = haylen::core::ContractValues::toC(value.start);
            result.phase = static_cast<std::uint32_t>(value.phase);
            result.duration = value.duration;
            result.travel = value.travel;
            return result;
        }
        [[nodiscard]] static Finger fromC(const HaylenInputRecognizerFinger& value) noexcept {
            Finger result;
            result.id = value.id;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.start = haylen::core::ContractValues::fromC(value.start);
            result.phase = static_cast<TouchPhase>(value.phase);
            result.duration = value.duration;
            result.travel = value.travel;
            result.next = value.header.next;
            return result;
        }
    };

    // The input of a frame that a recognizer reads.
    struct Frame {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_RECOGNIZER_FRAME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Recognizer.Frame";

        float seconds{};
        std::span<const HaylenInputRecognizerFinger> fingers{};
        bool mouseDown{};
        haylen::math::Vec2 mousePosition{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputRecognizerFrame toC(const Frame& value) noexcept {
            HaylenInputRecognizerFrame result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.seconds = value.seconds;
            result.fingers = value.fingers.data();
            result.fingersCount = value.fingers.size();
            result.mouseDown = value.mouseDown;
            result.mousePosition = haylen::core::ContractValues::toC(value.mousePosition);
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenInputRecognizerFrame& value) noexcept {
            Frame result;
            result.seconds = value.seconds;
            result.fingers = value.fingersCount == 0 ? std::span<const HaylenInputRecognizerFinger>() : std::span<const HaylenInputRecognizerFinger>(value.fingers, value.fingersCount);
            result.mouseDown = value.mouseDown;
            result.mousePosition = haylen::core::ContractValues::fromC(value.mousePosition);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.input.Recognizer";

    RecognizerClient() = default;
    explicit RecognizerClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputRecognizerTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->update == nullptr) {
            return "the function \"update\"";
        }
        if (table->cancel == nullptr) {
            return "the function \"cancel\"";
        }
        return {};
    }

    void update(const RecognizerClient::Frame& frame) const {
        const HaylenInputRecognizerFrame frameValue = RecognizerClient::Frame::toC(frame);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, &frameValue, failure.getError());
        failure.check(code, kName, "update");
    }

    void cancel() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->cancel(self, failure.getError());
        failure.check(code, kName, "cancel");
    }

  private:
    const HaylenInputRecognizerTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
