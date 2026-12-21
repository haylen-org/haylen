#include "conversation/ConversationPlugin.hpp"

#include <memory>
#include <string_view>

#include "haylen/assets/Manager.hpp"
#include "haylen/conversation/Conversation.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::conversation {

void ConversationPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.conversation");
    definition.setName("Conversation");
    definition.provide(*this);
    definition.provide(ConversationsClient::kName, conversations.getObject());
}

void ConversationPlugin::start(core::Engine& engine) {
    conversations.start(engine);
    // clang-format off
    engine.getAssets().addType<std::shared_ptr<conversation::Conversation>, std::shared_ptr<conversation::Conversation>, conversation::Conversation>({
        .name = "conversation",
        .extensions = {".conversation"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) {
            const core::Json document = core::JsonReader::parse(std::string_view(reinterpret_cast<const char*>(request.bytes.data()), request.bytes.size()), request.path);
            return std::make_shared<Conversation>(Conversation::parse(core::JsonReader(document, request.path)));
        },
        .finalize = [](std::shared_ptr<conversation::Conversation> decoded, const assets::Manager::Request&) { return decoded; },
    }, getLifetime());
    // clang-format on
}

} // namespace haylen::conversation
