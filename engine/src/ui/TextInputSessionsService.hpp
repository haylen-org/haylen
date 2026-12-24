#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/SlotMap.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/platform/TextInputClient.hpp"
#include "haylen/ui/TextInputSessionClient.hpp"
#include "haylen/ui/TextInputSessionsProvider.hpp"
#include "haylen/ui/layers/Layer.hpp"
#include "ui/editing/TextEditing.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ui {

class Ui;

// The provider of `haylen.ui.TextInputSessions`, which edits a field that a plugin draws itself through the text input of the platform, one session at a time. A native field of the platform edits the text itself, and elsewhere the session edits it from the characters and the keys of the window, with the conventions of the keys of the system, as a field of the GUIs does. A session ends once it is removed, its owner ends, the platform ends the editing or another field takes the input.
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

    // Hands the edits, the characters, the keys and the actions of the field of the session to it before the GUIs hear them, in the layer stack while a session lasts.
    class Listener final : public Layer {
      public:
        explicit Listener(TextInputSessionsService& owner) noexcept : sessions(owner) {}

        [[nodiscard]] int getOrder() const noexcept override {
            return kDebugOrder - 1;
        }
        bool handleKey(const KeyEvent& event) override {
            return sessions.hearKey(event);
        }
        bool handleText(const TextEvent& event) override {
            return sessions.hear(event);
        }

      private:
        TextInputSessionsService& sessions;
    };

    // Returns the session that edits while its owner lasts, and null otherwise.
    [[nodiscard]] const Session* findLiveSession() const;
    [[nodiscard]] bool hear(const TextEvent& event);
    [[nodiscard]] bool hearKey(const KeyEvent& event);
    [[nodiscard]] platform::TextInput& getInput() const;

    static void checkSelection(const platform::TextInputClient::Field& field);

    // Takes the field that the plugin gave, which the session edits itself where the platform has no native field.
    void follow(const platform::TextInputClient::Field& field);

    // Hands the plugin the text and the selection of the field once an edit of the session changed them.
    void report(const TextEditing::Result& result);

    // Ends the current session, and tells its plugin when the plugin did not end it itself.
    void leave(bool pluginEnded);

    // Takes the current session out and lets its field go, and returns it so its plugin hears the end, or nothing without a session.
    std::optional<Session> take();
    static void tellEnd(const Session& session);

    Ui& ui;
    core::Engine* engine = nullptr;
    core::SlotMap<Session> sessions;
    HaylenHandle current = 0;
    platform::TextInput::Field edited;
    TextEditing editing;
    core::Lifetime pluginLifetime;
    std::shared_ptr<Listener> listener;
};

} // namespace haylen::ui
