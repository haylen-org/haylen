#pragma once

#include <array>
#include <memory>
#include <string>
#include <string_view>

#include "3d/graphics/Registration3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/Antialiasing3D.hpp"
#include "haylen/3d/graphics/PostEffect3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics3d {

// What the engine and its plugins add to the views by name: the effects, the antialiasings, the effects of the lens, the tone mappings and the passes.
class RendererExtensions3D final {
  public:
    using EffectEntry = Registration3D<std::shared_ptr<ViewEffect3D>>;
    using ToneEntry = Registration3D<graphics::Shader>;
    using AntialiasingEntry = Registration3D<std::shared_ptr<Antialiasing3D>>;
    using PostEffectEntry = Registration3D<std::shared_ptr<PostEffect3D>>;
    using PassEntry = Registration3D<Renderer3D::PassOptions>;

    explicit RendererExtensions3D(RendererState3D& state) noexcept : shared(state) {}

    void addBuiltInToneMappings();
    void loadToneMappings();
    core::Connection addEffect(std::string name, std::shared_ptr<ViewEffect3D> effect, core::Lifetime owner);
    core::Connection addAntialiasing(std::string name, std::shared_ptr<Antialiasing3D> antialiasing, core::Lifetime owner);
    core::Connection addPostEffect(std::string name, std::shared_ptr<PostEffect3D> effect, core::Lifetime owner);
    [[nodiscard]] std::shared_ptr<PostEffect3D> findPostEffect(std::string_view name) const;
    core::Connection addToneMapping(std::string name, graphics::Shader shader, core::Lifetime owner);
    core::Connection addPass(std::string name, Renderer3D::PassOptions options, core::Lifetime owner);
    void takePasses(ViewState3D& view) const;

    [[nodiscard]] const EffectEntry::Registry& getEffects() const noexcept {
        return effects;
    }
    [[nodiscard]] const ToneEntry::Registry& getToneMappings() const noexcept {
        return toneMappings;
    }
    [[nodiscard]] const AntialiasingEntry::Registry& getAntialiasings() const noexcept {
        return antialiasings;
    }
    [[nodiscard]] const PostEffectEntry::Registry& getPostEffects() const noexcept {
        return postEffects;
    }
    [[nodiscard]] const PassEntry::Registry& getPasses() const noexcept {
        return passes;
    }

  private:
    // The tone mappings of the engine by their names, whose packages are the shader packages of 3D `tone3d-<name>`.
    static constexpr std::array<std::string_view, 6> kBuiltInToneMappings{"agx", "aces", "reinhard", "cineon", "neutral", "none"};

    RendererState3D& shared;
    EffectEntry::Registry effects;
    ToneEntry::Registry toneMappings;
    AntialiasingEntry::Registry antialiasings;
    PostEffectEntry::Registry postEffects;
    PassEntry::Registry passes;
};

} // namespace haylen::graphics3d
