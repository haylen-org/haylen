#include "conversation/ConversationPlugin.hpp"

#include <memory>
#include <string_view>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/conversation/Conversation.hpp"
#include "haylen/conversation/FunctionsClient.hpp"
#include "haylen/conversation/StepTypesClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::conversation {

void ConversationPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.conversation");
    definition.setName("Conversation");
    definition.provide(*this);
    definition.provide(extensions);
    definition.provide(ConversationsClient::kName, conversations.getObject());
    definition.provide(FunctionsClient::kName, functions.getObject());
    definition.provide(StepTypesClient::kName, stepTypes.getObject());
}

void ConversationPlugin::start(core::Engine& engine) {
    conversations.start(engine);
    functions.start(engine.getKernel().getLifetimes());
    stepTypes.start(engine.getKernel().getLifetimes());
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
