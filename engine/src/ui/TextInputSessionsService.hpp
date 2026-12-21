#pragma once

#include <cstdint>
#include <memory>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/SlotMap.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/platform/TextInputClient.hpp"
#include "haylen/ui/TextInputSessionClient.hpp"
#include "haylen/ui/TextInputSessionsProvider.hpp"
#include "haylen/ui/layers/Layer.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ui {

class Ui;

// The provider of `haylen.ui.TextInputSessions`, which edits a field that a plugin draws itself through the native text input of the platform, one session at a time. A session ends once it is removed, its owner ends, the platform ends the editing or another field takes the input.
class TextInputSessionsService final : public TextInputSessionsProvider {
  public:
    explicit TextInputSessionsService(Ui& owner) noexcept : ui(owner) {}

    // Takes the engine and the lifetime of the plugin, which the layer that hears the edits of the field of a session takes while a session lasts.
    void start(core::Engine& owner, core::Lifetime lifetime);
    void stop();

    // Ends the session whose owner ended or whose field no longer holds the input, once a frame.
    void update();

    [[nodiscard]] HaylenHandle add(const platform::TextInputClient::Field& field, TextInputSessionClient session, HaylenOwner owner) override;
    void update(HaylenHandle session, const platform::TextInputClient::Field& field) override;
    void remove(HaylenHandle session) override;

  private:
    struct Session {
        std::uint64_t field = 0;
        TextInputSessionClient client;
        core::Lifetime owner;
    };

    // Hands the edits and the actions of the native field of the session to it before the GUIs hear them, in the layer stack while a session lasts.
    class Listener final : public Layer {
      public:
        explicit Listener(TextInputSessionsService& owner) noexcept : sessions(owner) {}

        [[nodiscard]] int getOrder() const noexcept override {
            return kDebugOrder - 1;
        }
        bool handleText(const TextEvent& event) override {
            return sessions.hear(event);
        }

      private:
        TextInputSessionsService& sessions;
    };

    [[nodiscard]] bool hear(const TextEvent& event);
    [[nodiscard]] platform::TextInput& getInput() const;

    // Ends the current session, and tells its plugin when the plugin did not end it itself.
    void leave(bool pluginEnded);

    Ui& ui;
    core::Engine* engine = nullptr;
    core::SlotMap<Session> sessions;
    HaylenHandle current = 0;
    platform::TextInput::Field edited;
    core::Lifetime pluginLifetime;
    std::shared_ptr<Listener> listener;
};

} // namespace haylen::ui
