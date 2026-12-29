#include "input/RecognizersService.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/HeldCallback.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/input/Recognizers.hpp"

namespace haylen::input {

// A type that is no word or that another recognizer names fails as invalid, with the sentence that names it.
HaylenHandle RecognizersService::add(input::RecognizerClient recognizer, std::span<const HaylenString> types, HaylenOwner owner) {
    std::vector<std::string> names;
    std::vector<std::string_view> views;
    for (const HaylenString type : types) {
        names.emplace_back(core::ContractValues::fromC(type));
    }

    for (const std::string& name : names) {
        views.emplace_back(name);
    }

    auto reader = std::make_shared<Reader>(Reader{.recognizer = recognizer, .fingers = {}});
    // clang-format off
    input::Recognizers::Recognizer entry{
        .update = [reader](const input::Input& input) { reader->update(input); },
        .cancel = [reader] { reader->recognizer.cancel(); },
    };
    // clang-format on

    core::Connection connection;
    try {
        connection = recognizers.add(std::move(entry), views, core::Owners(engine->getKernel()).toLifetime(owner));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    std::erase_if(added, [](const auto& item) { return !item.second.connection.isConnected(); });
    const HaylenHandle id = next++;
    added.emplace(id, Added{.connection = std::move(connection), .types = std::move(names)});
    return id;
}

void RecognizersService::remove(HaylenHandle recognizer) {
    require(recognizer).connection.disconnect();
    added.erase(recognizer);
}

// A recognizer emits only the types it named, so two plugins never emit gestures under the name of the other.
void RecognizersService::emit(HaylenHandle recognizer, const input::RecognizersClient::Gesture& gesture) {
    const Added& entry = require(recognizer);
    if (std::ranges::find(entry.types, gesture.type) == entry.types.end()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The recognizer {} names no gesture type \"{}\".", recognizer, gesture.type));
    }

    recognizers.emit({.type = gesture.type, .position = gesture.position, .delta = gesture.delta, .scale = gesture.scale, .rotation = gesture.rotation});
}

// The service holds the callback before anything can fail, so a refused listener is released too.
void RecognizersService::listen(HaylenCallback heard, HaylenOwner owner) {
    core::ContractCallback callback(heard);
    if (!callback.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A listener of the gestures needs a callback.");
    }

    const core::Lifetime lifetime = core::Owners(engine->getKernel()).toLifetime(owner);
    const auto held = std::make_shared<core::HeldCallback>(lifetime, std::move(callback));
    // clang-format off
    static_cast<void>(listeners.connect([held](const input::Gesture& gesture) {
        const HaylenInputRecognizersGesture arguments = input::RecognizersClient::Gesture::toC({.type = gesture.type, .position = gesture.position, .delta = gesture.delta, .scale = gesture.scale, .rotation = gesture.rotation});
        held->invoke(arguments.header);
    }, {.priority = 0, .once = false, .owner = lifetime, .queue = nullptr}));
    // clang-format on
}

// A gesture that a listener emits joins the next frame, so the gestures of this one stay as they are.
std::vector<std::exception_ptr> RecognizersService::notify() {
    std::vector<std::exception_ptr> failures;
    for (const input::Gesture& gesture : recognizers.getGestures()) {
        std::ranges::move(listeners.emitCollecting(gesture), std::back_inserter(failures));
    }

    return failures;
}

RecognizersService::Added& RecognizersService::require(HaylenHandle recognizer) {
    const auto found = added.find(recognizer);
    if (found == added.end() || !found->second.connection.isConnected()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The gesture recognizer {} was removed or its owner ended.", recognizer));
    }

    return found->second;
}

void RecognizersService::Reader::update(const input::Input& input) {
    fingers.clear();
    for (const input::Touch& touch : input.getTouches()) {
        const input::RecognizerClient::Finger finger{.id = touch.id, .position = touch.position, .start = touch.startPosition, .phase = touch.phase, .duration = touch.duration, .travel = touch.travel};
        fingers.push_back(input::RecognizerClient::Finger::toC(finger));
    }

    recognizer.update({.seconds = input.getFrameSeconds(), .fingers = fingers, .mouseDown = input.isMouseDown(input::MouseButton::Left), .mousePosition = input.getMousePosition()});
}

} // namespace haylen::input
