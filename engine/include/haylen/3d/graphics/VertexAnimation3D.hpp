#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/VertexAnimationData3D.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics {
class Device;
}

namespace haylen::graphics3d {

// Shared handle to the clips of a mesh whose frames the vertex stage reads from a texture, the asset `vertexAnimation3d`, so thousands of instances of the mesh, such as the people of a stadium, each play a clip at their own time in a few draws, without a skeleton or an animator. The custom data of each instance says what it plays, so nothing runs for an instance while it plays.
class VertexAnimation3D final {
    struct State;

  public:
    // What an instance plays: a clip by its place, how fast, backward below 0 and still at 0, and the seconds of the clip where it starts at the time of its world.
    struct Playback {
        std::size_t clip = 0;
        float speed = 1.0F;
        float time = 0.0F;
        double worldTime = 0.0;
    };

    // Makes the mesh and the texture of the frames, on the frame thread. Throws `std::invalid_argument` for more frames than the textures of the device hold, and as `Mesh3D::create` and `graphics::Device::createTexture` do.
    [[nodiscard]] static VertexAnimation3D create(graphics::Device& device, const VertexAnimationData3D& data, std::string_view label = {});

    // Returns an animation that shares the state of the one that `owner` holds and keeps `owner` alive for as long as it lives, such as the asset of a file.
    [[nodiscard]] static VertexAnimation3D share(std::shared_ptr<const VertexAnimation3D> owner) noexcept;

    VertexAnimation3D() = default;

    [[nodiscard]] bool isValid() const noexcept {
        return state != nullptr;
    }

    // The mesh that every instance shows, whose bounds hold every frame of every clip, and the texture of the frames.
    [[nodiscard]] const Mesh3D& getMesh() const;
    [[nodiscard]] const graphics::Texture& getTexture() const;

    [[nodiscard]] std::span<const VertexAnimationData3D::Clip> getClips() const;
    [[nodiscard]] std::optional<std::size_t> findClip(std::string_view name) const;

    // The place of the material of each slot of the mesh among the materials of the model that the animation came from.
    [[nodiscard]] std::span<const std::optional<std::size_t>> getMaterials() const;

    // The four numbers that an instance takes as its custom data to play a clip: the seconds that its clip runs ahead of the time of its world, its speed and the place of its clip, with the fourth number at 0 for the app. Throws `std::out_of_range` for a clip that the animation lacks and `std::invalid_argument` for numbers that are not finite.
    [[nodiscard]] math::Vec4 getCustomData(const Playback& playback) const;

    // Writes the clips and the texture of the frames into a material whose surface shader pastes the block `haylen_vertex_animation3d`. Throws `std::invalid_argument` for a material of another shader.
    void writeTo(Material3D& material) const;

    // Makes a material of the surface shader `vertexAnimation` of the engine that plays the animation and looks like the source, such as the material of the model for a slot: its base color with its texture at the coordinates it reads them, its roughness, its metallic share, the light it gives off, its alpha and how it draws. The surface reads no other texture and lights every lit model as `Lit`.
    [[nodiscard]] Material3D makeMaterial(const graphics::Shader& surface, const Material3D& source) const;

    // Makes the material of every slot of the mesh from the materials of the model that the animation came from, in their order there, with the default material of glTF for a slot without one. Throws `std::invalid_argument` for a list that lacks the material of a slot.
    [[nodiscard]] std::vector<Material3D> makeMaterials(const graphics::Shader& surface, std::span<const Material3D> sources) const;

    [[nodiscard]] bool operator==(const VertexAnimation3D& other) const noexcept {
        return state == other.state;
    }

  private:
    explicit VertexAnimation3D(std::shared_ptr<State> value) noexcept : state(std::move(value)) {}

    [[nodiscard]] const State& getState() const;

    std::shared_ptr<State> state;
};

} // namespace haylen::graphics3d
