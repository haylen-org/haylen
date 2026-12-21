#pragma once

#include <array>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"

namespace retro {

// A plugin of the app that adds the retro screen to the 3D renderer as an effect of the post chain, a pass of its own at the stage of the display that splits the colors, draws soft scanlines and darkens the corners of every view whose camera names it.
class RetroScreen final : public haylen::core::Plugin {
  public:
    static constexpr std::string_view kEffect = "retroScreen";
    static constexpr std::array<float, 1> kStrength{0.35F};
    static constexpr std::array<float, 1> kLines{180.0F};
    static constexpr std::array<float, 1> kBleed{1.5F};

    void define(haylen::core::PluginDefinition& definition) override;
    void start(haylen::core::Engine& engine) override;

  private:
    HaylenObject graphics3d{};
};

} // namespace retro
