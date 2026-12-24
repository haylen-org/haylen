#pragma once

#include <exception>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/input/Gesture.hpp"
#include "haylen/input/RecognizerClient.hpp"
#include "haylen/input/RecognizersProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::input {
class Input;
class Recognizers;
} // namespace haylen::input

namespace haylen::input {

// The provider of `haylen.input.Recognizers`, which adds the recognizers of plugins to the recognizers of the input of the player and tells the listeners of plugins every gesture. Each one reads the fingers and the mouse of every frame in the units of the design of the app and emits the gestures of the types it names, until it is removed or its owner ends.
class RecognizersService final : public input::RecognizersProvider {
  public:
    explicit RecognizersService(input::Recognizers& target) noexcept : recognizers(target) {}

    // Takes the engine, whose lifetimes turn the owners of the contract into the owners of the recognizers, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(input::RecognizerClient recognizer, std::span<const HaylenString> types, HaylenOwner owner) override;
    void remove(HaylenHandle recognizer) override;
    void emit(HaylenHandle recognizer, const input::RecognizersClient::Gesture& gesture) override;
    void listen(HaylenCallback heard, HaylenOwner owner) override;

    // Tells every listener the gestures of the frame, which the input plugin does once the recognizers ran, and returns the failure of each one that failed.
    [[nodiscard]] std::vector<std::exception_ptr> notify();

    // Lets go of the listeners as the app stops.
    void stop() noexcept {
        listeners.clear();
    }

  private:
    struct Added {
        core::Connection connection;
        std::vector<std::string> types;
    };

    // The fingers that one recognizer reads in a frame, which keep their memory from frame to frame.
    struct Reader {
        input::RecognizerClient recognizer;
        std::vector<HaylenInputRecognizerFinger> fingers;

        void update(const input::Input& input);
    };

    [[nodiscard]] Added& require(HaylenHandle recognizer);

    input::Recognizers& recognizers;
    core::Engine* engine = nullptr;
    core::Signal<const input::Gesture&> listeners;
    std::map<HaylenHandle, Added> added;
    HaylenHandle next = 1;
};

} // namespace haylen::input
