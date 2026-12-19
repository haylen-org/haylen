#include "plugins/RecognizersService.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/input/Recognizers.hpp"

namespace haylen::plugins {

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
        connection = recognizers.add(std::move(entry), views, engine->getKernel().getLifetimes().toLifetime(owner));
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
        const input::RecognizerClient::Finger finger{.id = touch.id, .position = touch.position, .start = touch.startPosition, .phase = touch.phase, .duration = touch.duration};
        fingers.push_back(input::RecognizerClient::Finger::toC(finger));
    }

    recognizer.update({.seconds = input.getFrameSeconds(), .fingers = fingers, .mouseDown = input.isMouseDown(input::MouseButton::Left), .mousePosition = input.getMousePosition()});
}

} // namespace haylen::plugins
