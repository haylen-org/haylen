#pragma once

#include <string_view>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/ui/MessageStyle.hpp"
#include "haylen/ui/MessageStyleClient.hpp"
#include "haylen/ui/MessageStylesProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ui {

class Ui;

// The provider of `haylen.ui.MessageStyles`, which adds the styles of a plugin of any language to the styles of the messages, the same list that C++ adds to. It reads the traits of a style as it adds it, and a style leaves once it is removed or its owner ends.
class MessageStylesService final : public MessageStylesProvider {
  public:
    explicit MessageStylesService(Ui& owner) noexcept : ui(owner) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, MessageStyleClient style, HaylenOwner owner) override;
    void remove(HaylenHandle style) override;

  private:
    // Turns the traits that a style describes into a style, and throws `std::invalid_argument` for a value that the contract does not describe.
    [[nodiscard]] static MessageStyle toStyle(std::string_view name, const MessageStyleClient::Traits& described);

    Ui& ui;
    core::Engine* engine = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::ui
