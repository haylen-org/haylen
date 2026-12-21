#pragma once

#include "conversation/ConversationsService.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::conversation {

// The built-in plugin `haylen.conversation`, which registers the `conversation` asset type for `.conversation` files, which are read on a worker thread, and provides the walks through conversations of `haylen.conversation.Conversations` to plugins of every language.
class ConversationPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.conversation.Conversation";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;

  private:
    ConversationsService conversations;
};

} // namespace haylen::conversation
