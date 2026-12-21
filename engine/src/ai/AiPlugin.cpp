#include "ai/AiPlugin.hpp"

#include "haylen/ai/InfluenceMapsClient.hpp"
#include "haylen/ai/PerceptionsClient.hpp"

namespace haylen::ai {

void AiPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.ai");
    definition.setName("AI");
    definition.provide(InfluenceMapsClient::kName, maps.getObject());
    definition.provide(PerceptionsClient::kName, perceptions.getObject());
}

void AiPlugin::start(core::Engine& engine) {
    maps.start(engine);
    perceptions.start(engine);
}

} // namespace haylen::ai
