#pragma once

#include "conversation/ConversationsService.hpp"
#include "conversation/FunctionsService.hpp"
#include "conversation/StepTypesService.hpp"
#include "haylen/conversation/Extensions.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::conversation {

// The built-in plugin `haylen.conversation`, which registers the `conversation` asset type for `.conversation` files, which are read on a worker thread, provides the walks through conversations of `haylen.conversation.Conversations` to plugins of every language, and keeps the functions and the kinds of steps that plugins add through `haylen.conversation.Functions` and `haylen.conversation.StepTypes`, which C++ reaches as the service `conversation::Extensions`.
class ConversationPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.conversation.Conversation";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;

  private:
    Extensions extensions;
    ConversationsService conversations{extensions};
    FunctionsService functions{extensions};
    StepTypesService stepTypes{extensions};
};

} // namespace haylen::conversation
