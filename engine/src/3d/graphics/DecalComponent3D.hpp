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
#include "haylen/3d/graphics/DecalInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

// The `decal3d` component type of 3D nodes: a decal of the render world of the world of its tree at the world position and rotation of its node, which projects along the negative z axis of its node onto the surfaces inside its box, whose size the world scale of the node multiplies. After the scenes update, in every frame, it places the decal of every component, so a decal follows its node wherever it moves, and the decal of a node that is off does not show.
class DecalComponent3D final : public nodes::ComponentType {
  public:
    // The options of the decal, whose position and rotation come from the node, with the package paths of its textures and its region as a place, a width and a height. A texture made in code has no path, and the component keeps it while its path stays empty.
    struct Settings {
        RenderWorld3D::DecalOptions decal{};
        std::string baseColorTexture{};
        std::string normalTexture{};
        std::string ormTexture{};
        std::string emissiveTexture{};
        math::Vec4 region{0.0F, 0.0F, 1.0F, 1.0F};

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // One component: its node, its values and its decal in the render world of its tree.
    struct Entry {
        nodes3d::Node3D node{};
        Settings settings{};
        std::optional<DecalInstance3D> instance{};
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const DecalComponent3D& decalType, nodes3d::NodeTree3D& owner, assets::Manager& manager);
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

        // Hands the settings to the decal of the component, with the errors of `RenderWorld3D::setDecal`, after it loaded the textures of the paths that changed, with the errors of the assets of the engine.
        void apply(std::size_t index) override;
        void copy(std::size_t index, const nodes::Node& node) override;

        // Follows the render world of the tree and places the decal of every component at its node, hidden for a node that is off.
        void run(nodes::Phase phase, const Batch& batch) override;

        [[nodiscard]] Entry& at(std::size_t index) noexcept {
            return entries[index];
        }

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

    // Registers the values of the type in the types of the engine. The type finds the render world of a tree through the attachments of the type of meshes and loads textures through the assets of the engine.
    DecalComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, assets::Manager& manager);

    // The options of a decal at the world transform of a node, whose scale multiplies its size. A decal of a node whose scale is 0 along an axis has no box, so it does not show.
    [[nodiscard]] static RenderWorld3D::DecalOptions placeAt(const RenderWorld3D::DecalOptions& decal, const nodes3d::Node3D& node);

    // The options of the decal of a component of this type, and the options that it shows from now on, with the errors of `RenderWorld3D::addDecal`. Its position and rotation come from the node. Throws as `nodes::ComponentStore::locate` does.
    [[nodiscard]] static RenderWorld3D::DecalOptions getDecal(const nodes::Component& component);
    static void setDecal(const nodes::Component& component, const RenderWorld3D::DecalOptions& decal);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "decal3d";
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
    // The textures of colors and those of values, whose numbers no color space changes.
    static constexpr graphics::Texture::Options kColorOptions{.filter = graphics::Texture::Filter::Linear};
    static constexpr graphics::Texture::Options kValueOptions{.filter = graphics::Texture::Filter::Linear, .colorSpace = graphics::Texture::ColorSpace::Linear};

    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::AfterTransforms};

    // The pool of a component and its place in it.
    [[nodiscard]] static std::pair<Pool&, std::size_t> locate(const nodes::Component& component);

    std::shared_ptr<const MeshComponent3D> meshes;
    assets::Manager& assets;
};

} // namespace haylen::graphics3d
