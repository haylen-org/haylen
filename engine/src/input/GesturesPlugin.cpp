#include "input/GesturesPlugin.hpp"

#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/input/Gesture.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Recognizers.hpp"
#include "haylen/platform/Accessibility.hpp"

namespace haylen::input {

void GesturesPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.input.gestures");
    definition.setName("Gestures");
    definition.provide(gestures);
    definition.require(Input::kService, inputObject);
}

// The gestures join the recognizers of plugins through the same list, with the lifetime of the plugin.
void GesturesPlugin::start(core::Engine& engine) {
    Input& input = engine.getService<Input>();
    gestures.follow(input);

    Recognizers& list = input.getRecognizers();
    // clang-format off
    Recognizers::Recognizer recognizer{
        .update = [this, &engine, &list](const Input& state) {
            gestures.update(state, state.getFrameSeconds(), engine.getAccessibility().getSettings().doubleClickInterval);
            for (const Gesture& gesture : gestures.getGestures()) {
                list.emit(gesture);
            }
        },
        .cancel = [this] { gestures.cancel(); },
    };
    // clang-format on
    list.add(std::move(recognizer), Gesture::kBuiltInTypes, getLifetime());
}

} // namespace haylen::input
