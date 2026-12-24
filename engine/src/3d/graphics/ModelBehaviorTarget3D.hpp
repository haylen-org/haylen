#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/ModelCopies3D.hpp"
#include "3d/graphics/ModelInstancer3D.hpp"
#include "3d/graphics/ModelNodes3D.hpp"
#include "3d/graphics/ModelParts3D.hpp"
#include "3d/graphics/ModelVideos3D.hpp"
#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/3d/gltf/GltfAnimationPointer3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/nodes/BehaviorReference3D.hpp"
#include "haylen/3d/nodes/BehaviorTarget3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics3d {

// One copy of a model as the behavior graphs of its file act on it: the properties of the glTF object model by their pointers, the animations of the file, the camera that shows the copy, and the events that the graph sends to the app. The global space of a graph is the space of the root of the copy, so a graph moves its model alike wherever the app places it. A value that a property never takes, such as a rotation of length 0, leaves the property as it is, and the log says so once for each property.
class ModelBehaviorTarget3D final : public nodes3d::BehaviorTarget3D {
  public:
    // An event that the graph sent, with the place of its values among the values that wait.
    struct Sent {
        std::size_t event = 0;
        std::size_t firstValue = 0;
        std::size_t valueCount = 0;
    };

    // The copies, what they play and the renderer must outlive the target.
    ModelBehaviorTarget3D(const ModelCopies3D::Placed& copy, const nodes3d::Node3D& root, const ModelInstancer3D::Types& kinds, ModelCopies3D& copies, ModelMedia3D& media, const Renderer3D& drawing);

    [[nodiscard]] std::optional<Property> findProperty(std::string_view pointer) override;
    [[nodiscard]] nodes3d::BehaviorValue3D getProperty(const Property& property) override;
    void setProperty(const Property& property, const nodes3d::BehaviorValue3D& value) override;
    [[nodiscard]] std::size_t getNodeCount() const override;
    [[nodiscard]] std::optional<std::size_t> getParent(std::size_t node) const override;
    [[nodiscard]] std::size_t getAnimationCount() const override;
    [[nodiscard]] AnimationRange getAnimationRange(std::size_t animation) const override;
    void applyAnimation(std::size_t animation, double time) override;
    void sendEvent(std::size_t event, std::span<const nodes3d::BehaviorValue3D> values) override;
    void logMessage(std::int32_t severity, std::string_view message) override;

    [[nodiscard]] const Model3D& getModel() const noexcept {
        return model;
    }
    [[nodiscard]] const ModelNodes3D& getNodes() const noexcept {
        return nodes;
    }

    // The events that the graph sent since the last `clearSent`, in their order, with their values.
    [[nodiscard]] std::span<const Sent> getSent() const noexcept {
        return sent;
    }
    [[nodiscard]] std::span<const nodes3d::BehaviorValue3D> getValues(const Sent& event) const {
        return std::span<const nodes3d::BehaviorValue3D>(sentValues).subspan(event.firstValue, event.valueCount);
    }
    void clearSent() noexcept;

    // A point and a turn of the world in the space of the root of the copy.
    [[nodiscard]] math::Vec3 toCopy(math::Vec3 point) const;

  private:
    using Value = nodes3d::BehaviorValue3D;
    using Type = nodes3d::BehaviorValue3D::Type;

    // What a property is: a part of the file that never changes, a property that a pointer of an animation names too, one morph weight of a node, the matrix of a node in its parent and in the copy, the light of a profile of a node, a light of an environment, and the camera that shows the copy.
    enum class Kind : std::uint8_t {
        Constant,
        Object,
        Weight,
        Matrix,
        GlobalMatrix,
        ProfileColor,
        ProfileMultiplier,
        EnvironmentIntensity,
        EnvironmentRotation,
        ViewPosition,
        ViewRotation,
        ViewAspectRatio,
        ViewYfov,
        ViewPerspectiveZnear,
        ViewPerspectiveZfar,
        ViewXmag,
        ViewYmag,
        ViewOrthographicZnear,
        ViewOrthographicZfar,
    };

    // A property that a pointer found, whose place is its id.
    struct Slot {
        Kind kind = Kind::Constant;
        Property property{};
        Value constant{};
        gltf::GltfAnimationPointer3D pointer{};
        std::size_t index = 0;
        std::size_t weight = 0;
        std::string text{};
        bool warned = false;
    };

    // The pointers of the properties of a node that `gltf::GltfAnimationPointer3D` does not name, with `#` for the index of the node, and those of the image-based lights.
    class NodePaths final : public core::EnumTable<Kind, NodePaths> {
      public:
        static constexpr std::array<Entry, 4> kNames{{{"/nodes/#/matrix", Kind::Matrix}, {"/nodes/#/globalMatrix", Kind::GlobalMatrix}, {"/nodes/#/extensions/EXT_lights_ies/color", Kind::ProfileColor}, {"/nodes/#/extensions/EXT_lights_ies/multiplier", Kind::ProfileMultiplier}}};
    };

    class EnvironmentPaths final : public core::EnumTable<Kind, EnvironmentPaths> {
      public:
        static constexpr std::array<Entry, 2> kNames{{{"/extensions/EXT_lights_image_based/lights/#/intensity", Kind::EnvironmentIntensity}, {"/extensions/EXT_lights_image_based/lights/#/rotation", Kind::EnvironmentRotation}}};
    };

    // The properties of the camera of the last view after `/extensions/KHR_interactivity/activeCamera/`.
    class ViewPaths final : public core::EnumTable<Kind, ViewPaths> {
      public:
        static constexpr std::array<Entry, 10> kNames{{{"position", Kind::ViewPosition}, {"rotation", Kind::ViewRotation}, {"perspective/aspectRatio", Kind::ViewAspectRatio}, {"perspective/yfov", Kind::ViewYfov}, {"perspective/znear", Kind::ViewPerspectiveZnear}, {"perspective/zfar", Kind::ViewPerspectiveZfar}, {"orthographic/xmag", Kind::ViewXmag}, {"orthographic/ymag", Kind::ViewYmag}, {"orthographic/znear", Kind::ViewOrthographicZnear}, {"orthographic/zfar", Kind::ViewOrthographicZfar}}};
    };

    // A track of an animation with the property that it moves, the factor from its numbers to those of the file, and its cursor.
    struct Track {
        const animation3d::Track3D* source = nullptr;
        gltf::GltfAnimationPointer3D pointer{};
        float scale = 1.0F;
        std::size_t cursor = 0;
    };

    // The tracks of an animation, which its first use binds.
    struct Animation {
        bool bound = false;
        AnimationRange range{};
        std::vector<Track> tracks{};
    };

    [[nodiscard]] std::optional<Slot> makeSlot(std::string_view pointer) const;
    [[nodiscard]] std::optional<Slot> makeNodeSlot(std::string_view pointer) const;
    [[nodiscard]] std::optional<Slot> makeEnvironmentSlot(std::string_view pointer) const;
    [[nodiscard]] static std::optional<Slot> makeViewSlot(std::string_view pointer);
    [[nodiscard]] std::optional<Slot> makeObjectSlot(std::string_view pointer) const;

    // Whether the file holds the property, so a pointer to one that it leaves out, such as the range of a light without one, names nothing.
    [[nodiscard]] bool holds(const gltf::GltfAnimationPointer3D& pointer) const;
    [[nodiscard]] bool holdsNode(const gltf::GltfAnimationPointer3D& pointer) const;
    [[nodiscard]] bool holdsCamera(const gltf::GltfAnimationPointer3D& pointer) const;
    [[nodiscard]] bool holdsLight(const gltf::GltfAnimationPointer3D& pointer) const;

    [[nodiscard]] Value readObject(const gltf::GltfAnimationPointer3D& pointer) const;
    [[nodiscard]] Value readView(Kind kind) const;

    // Give a property a value and return `false` for one that it never takes.
    [[nodiscard]] bool write(const Slot& slot, const Value& value);
    [[nodiscard]] bool writeObject(const gltf::GltfAnimationPointer3D& pointer, math::Vec4 value);
    [[nodiscard]] bool writeNode(const gltf::GltfAnimationPointer3D& pointer, math::Vec4 value);

    void bind(std::size_t index);
    void bindTrack(const animation3d::Track3D& track, std::vector<Track>& tracks) const;

    // The type of the values of a kind of property that the tables of pointers name.
    [[nodiscard]] static Type getType(Kind kind) noexcept;

    // The property of the node at an index, or of its camera or its light, that a track of a clip moves, by the name that the clip gives it.
    [[nodiscard]] std::optional<gltf::GltfAnimationPointer3D> findKeyed(std::size_t index, std::string_view property) const;

    Model3D model;
    ModelNodes3D nodes;
    ModelParts3D parts;
    ModelInstancer3D::Types types;
    const Renderer3D& renderer;
    std::vector<Slot> slots;
    std::map<std::string, std::size_t, std::less<>> found;
    std::vector<Animation> animations;
    std::vector<float> sampled;
    std::vector<Sent> sent;
    std::vector<Value> sentValues;
    std::size_t messageCount = 0;
};

} // namespace haylen::graphics3d
