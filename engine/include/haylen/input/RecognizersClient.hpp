// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `d32efe903ec15b1410ebc29b2b399315b14779f0ef603e1ee55bdcdd5711f14d`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/input/RecognizerClient.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::input {

// The client of the service `haylen.input.Recognizers`, which calls the table of its provider. The recognizers of gestures that plugins add, which run in each frame after the recognizer of the taps, double taps, long presses, swipes and pinches of the engine, and whose gestures the app reads in that frame next to those of the engine. Each recognizer names the types of the gestures that it emits, which no other recognizer names.
class RecognizersClient final {
  public:
    // A recognized gesture.
    struct Gesture {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_RECOGNIZERS_GESTURE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Recognizers.Gesture";

        std::string_view type{};
        haylen::math::Vec2 position{};
        haylen::math::Vec2 delta{};
        float scale{};
        float rotation{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputRecognizersGesture toC(const Gesture& value) noexcept {
            HaylenInputRecognizersGesture result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = haylen::core::ContractValues::toC(value.type);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.delta = haylen::core::ContractValues::toC(value.delta);
            result.scale = value.scale;
            result.rotation = value.rotation;
            return result;
        }
        [[nodiscard]] static Gesture fromC(const HaylenInputRecognizersGesture& value) noexcept {
            Gesture result;
            result.type = haylen::core::ContractValues::fromC(value.type);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.delta = haylen::core::ContractValues::fromC(value.delta);
            result.scale = value.scale;
            result.rotation = value.rotation;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.input.Recognizers";

    RecognizersClient() = default;
    explicit RecognizersClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputRecognizersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(RecognizerClient recognizer, std::span<const HaylenString> types, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, recognizer.getObject(), types.data(), types.size(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle recognizer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, recognizer, failure.getError());
        failure.check(code, kName, "remove");
    }

    void emit(HaylenHandle recognizer, const RecognizersClient::Gesture& gesture) const {
        const HaylenInputRecognizersGesture gestureValue = RecognizersClient::Gesture::toC(gesture);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->emit(self, recognizer, &gestureValue, failure.getError());
        failure.check(code, kName, "emit");
    }

    void listen(HaylenCallback heard, HaylenOwner owner) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listen(self, heard, owner, failure.getError());
        failure.check(code, kName, "listen");
    }

  private:
    const HaylenInputRecognizersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
