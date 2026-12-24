#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/MeshComponent3D.hpp"
#include "haylen/3d/graphics/LightInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

// The `light3d` component type of 3D nodes: a light of the render world of the world of its tree at the world position of its node, which shines along the negative z axis of its node, with the width of a rectangle or disk light along its x axis. After the scenes update, in every frame, it places the light of every component, so a light follows its node wherever it moves, and the light of a node that is off goes dark. The render world keeps the version of its lights while a light holds still.
class LightComponent3D final : public nodes::ComponentType {
  public:
    // The options of the light, whose position, direction and width axis come from the node, and the package paths of the IES file of its profile and of the texture of its cookie. A light without a path keeps what its options give it.
    struct Settings {
        lighting3d::Light3D light{};
        std::string profile{};
        std::string cookie{};

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // One component: its node, its values, its light in the render world of its tree and the path of the profile that its light took last.
    struct Entry {
        nodes3d::Node3D node{};
        Settings settings{};
        std::optional<LightInstance3D> instance{};
        std::string profilePath{};
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const LightComponent3D& lightType, nodes3d::NodeTree3D& owner, assets::Manager& manager);
        ~Pool() override;
        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;

        [[nodiscard]] std::size_t size() const noexcept override {
            return entries.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &entries[index].settings;
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &entries[index].settings;
        }

        // Hands the settings to the light of the component, with the errors of `RenderWorld3D::setLight`, after it loaded the profile and the cookie of a path that changed, with the errors of the assets of the engine.
        void apply(std::size_t index) override;
        void copy(std::size_t index, const nodes::Node& node) override;

        // Keeps the inner angle of the cone below the outer one, and the cone of a spot light that casts shadows below a right angle.
        void limit(std::size_t index, std::span<const core::TypeDescriptor::Property* const> written) override;

        // Follows the render world of the tree and places the light of every component at its node, dark for a node that is off.
        void run(nodes::Phase phase, const Batch& batch) override;

        [[nodiscard]] Entry& at(std::size_t index) noexcept {
            return entries[index];
        }
        [[nodiscard]] const Entry& at(std::size_t index) const noexcept {
            return entries[index];
        }

        // The node whose light shines as the instance, or an invalid node when no component of the pool holds it.
        [[nodiscard]] nodes3d::Node3D findNode(LightInstance3D instance) const noexcept;

      private:
        void releaseAll();
        void release(Entry& entry);
        void place(Entry& entry, bool active);

        std::shared_ptr<const MeshComponent3D> meshes;
        nodes3d::NodeTree3D& tree;
        assets::Manager& assets;
        std::vector<Entry> entries;
        std::shared_ptr<RenderWorld3D> attached;
    };

    // Registers the values of the type in the types of the engine. The type finds the render world of a tree through the attachments of the type of meshes and loads profiles and cookies through the assets of the engine.
    LightComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, assets::Manager& manager);

    // The options of a light at the world transform of a node, which shines along its negative z axis, with the width axis along its x axis.
    [[nodiscard]] static lighting3d::Light3D placeAt(const lighting3d::Light3D& light, const nodes3d::Node3D& node);

    // The options of the light of a component of this type, and the options that it shines with from now on, with the errors of `RenderWorld3D::addLight`. Its position, direction and width axis come from the node. Throws as `nodes::ComponentStore::locate` does.
    [[nodiscard]] static lighting3d::Light3D getLight(const nodes::Component& component);
    static void setLight(const nodes::Component& component, const lighting3d::Light3D& light);

    // The light of a component of this type in the render world of its tree, or nothing before it first shines. Throws as `getLight` does.
    [[nodiscard]] static std::optional<LightInstance3D> getInstance(const nodes::Component& component);

    // The node of the tree whose light shines as the instance in the render world of the tree, or an invalid node when none holds it.
    [[nodiscard]] nodes3d::Node3D findNode(nodes3d::NodeTree3D& tree, LightInstance3D instance) const;

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "light3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::vector<Asset> getAssets(const core::Json& options) const override;
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr graphics::Texture::Options kCookieOptions{.filter = graphics::Texture::Filter::Linear};
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::AfterTransforms};

    // The pool of a component and its place in it.
    [[nodiscard]] static std::pair<Pool&, std::size_t> locate(const nodes::Component& component);

    std::shared_ptr<const MeshComponent3D> meshes;
    assets::Manager& assets;
};

} // namespace haylen::graphics3d
