#pragma once

#include "ai/InfluenceMapsService.hpp"
#include "ai/PerceptionsService.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::ai {

// The built-in plugin `haylen.ai`, which provides the influence maps of `haylen.ai.InfluenceMaps` and the perceptions of agents of `haylen.ai.Perceptions` to plugins of every language.
class AiPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;

  private:
    InfluenceMapsService maps;
    PerceptionsService perceptions;
};

} // namespace haylen::ai
