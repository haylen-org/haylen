#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

// The `camera3d` component type of 3D nodes: a camera at the world position and rotation of its node, which looks along the negative z axis of its node, so a camera that a model places or that rides on a moving node goes where its node goes. Its projection is a property of the component, and the rest of the camera, how its view draws, starts from the camera of `Graphics3DPlugin::makeCamera` and changes with `setCamera`. The type runs in no phase, since an app asks for the camera of a component when it draws.
class CameraComponent3D final : public nodes::ComponentType {
  public:
    // Makes the camera that a new component starts from.
    using MakeCamera = std::function<Camera3D()>;

    // The camera of the component, whose position and rotation come from the node.
    struct Settings {
        Camera3D camera{};

        static void describe(core::TypeBuilder<Settings>& type);
    };

    struct Entry {
        nodes3d::Node3D node{};
        Settings settings{};
    };

    class Pool final : public nodes::ComponentPool {
      public:
        explicit Pool(const CameraComponent3D& cameraType);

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
        void copy(std::size_t index, const nodes::Node& node) override;

        // Keeps the near plane in front of the far one.
        void limit(std::size_t index, std::span<const core::TypeDescriptor::Property* const> written) override;
        void run(nodes::Phase phase, const Batch& batch) override;

        [[nodiscard]] Entry& at(std::size_t index) noexcept {
            return entries[index];
        }

      private:
        MakeCamera makeCamera;
        std::vector<Entry> entries;
    };

    // Registers the values of the type in the types of the engine, whose new components start from the camera that `make` gives.
    CameraComponent3D(core::TypeRegistry& types, MakeCamera make);

    // The camera of a component of this type at the world position and rotation of its node, and the camera that it draws with, whose position and rotation the node gives. Throws as `nodes::ComponentStore::locate` does.
    [[nodiscard]] static Camera3D getCamera(const nodes::Component& component);
    static void setCamera(const nodes::Component& component, Camera3D camera);

    // Draws the view of every camera of a tree with the name of its node, the space that it sees up to its far plane or its reach in debug drawings.
    void drawCameras(nodes::NodeTree& tree, DebugDraw3D& draw, math::Color color) const;

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "camera3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return {};
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};

    // The place of a component in the pool of its tree.
    [[nodiscard]] static Entry& locate(const nodes::Component& component);

    // The camera of a component at the place of its node.
    [[nodiscard]] static Camera3D place(const Entry& entry);

    MakeCamera makeCamera;
};

} // namespace haylen::graphics3d
