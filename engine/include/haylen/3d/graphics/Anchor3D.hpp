#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/ui/GuiAnchor.hpp"

namespace haylen::graphics3d {

class RenderWorld3D;

// Places a GUI over a point of a 3D world as a camera sees it, such as a name over a character, a note over a product or the marker of an objective. The anchor follows a fixed point, a node or a mesh instance, moved by an offset in meters, shrinks with the distance when it asks to, keeps to the edge of the view of its camera within the safe area with an arrow once its point leaves the view, and fades or hides behind the surfaces of the view once a renderer measures it, as `Renderer3D::addAnchor` describes. The camera must outlive the anchor.
class Anchor3D final : public ui::GuiAnchor {
  public:
    // What the anchor does while surfaces of the view cover its point: nothing, hide once more than half of the points around it are covered, or fade by the share that the view still sees.
    enum class Occlusion : std::uint8_t {
        None,
        Hide,
        Fade,
    };

    // The line from the GUI down to its target, such as a label lifted above a part by the offset, in its color or the text color of the theme without one, and its width in UI units.
    struct LeaderStyle {
        std::optional<math::Color> color{};
        float width = 1.5F;
    };

    // The offset in meters in the world from the target to the point, the leader that joins the GUI to its target, or none, the occlusion, whether the GUI keeps to the edge of the view of the camera within the safe area and shows an arrow there, the pivot of the GUI as a share of its size from its top-left corner, the distance in meters at which the GUI keeps its size, 0 for a GUI that never scales, and the limits of that scale, the seconds that the opacity takes to follow the occlusion, and the radius in pixels of the points around the anchor that the occlusion measures.
    struct Options {
        math::Vec3 offset{};
        std::optional<LeaderStyle> leader{};
        Occlusion occlusion = Occlusion::None;
        bool clampToScreen = false;
        bool arrow = true;
        math::Vec2 pivot{0.5F, 1.0F};
        float scaleDistance = 0.0F;
        float minScale = 0.25F;
        float maxScale = 1.0F;
        float fadeTime = 0.15F;
        float occlusionRadius = 4.0F;

        // Throws `std::invalid_argument` for an offset or a pivot that is not finite, a leader whose width is not a finite number above 0, a scale distance that is not a finite number of 0 or more, scales that are not finite numbers above 0 in order, or a fade time or an occlusion radius that is not a finite number of 0 or more.
        void check() const;
    };

    // A mesh instance of a render world as a target, which the anchor follows by the origin of its transform while the world and the instance exist.
    struct InstanceTarget {
        std::weak_ptr<RenderWorld3D> world;
        MeshInstance3D instance;
    };

    using Target = std::variant<math::Vec3, nodes3d::Node3D, InstanceTarget>;

    // Throws `std::invalid_argument` for options that `Options::check` refuses or a point target that is not finite.
    Anchor3D(const Camera3D& camera, Target target);
    Anchor3D(const Camera3D& camera, Target target, const Options& options);

    [[nodiscard]] Spot locate(const Frame& frame) override;

    [[nodiscard]] const Camera3D& getCamera() const noexcept {
        return camera;
    }
    [[nodiscard]] const Target& getTarget() const noexcept {
        return target;
    }
    void setTarget(Target value);
    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }
    void setOptions(const Options& value);

    // Returns the point in the world that the anchor sits on, its target moved by the offset, or nothing while the target is gone or hidden.
    [[nodiscard]] std::optional<math::Vec3> getWorldPoint() const;

    // The share of the points around the anchor that the view of its camera sees, from 0 to 1, which a renderer measures a frame or more after it draws them while the occlusion asks for it, and which is 1 until it does. A point outside the view or behind the camera is not seen, so an anchor out of sight reads 0. Throws `std::invalid_argument` for a share outside that range.
    [[nodiscard]] float getVisibility() const noexcept {
        return visibility;
    }
    void setVisibility(float value);

  private:
    // The leader of the frame, from the target as the camera projects it onto the display, while the target lies in front of the camera.
    [[nodiscard]] std::optional<Leader> getLeader(math::Vec3 point, const Frame& frame) const;

    // The opacity that the occlusion asks for while the point lies in front of the camera and inside the view.
    [[nodiscard]] float getOccludedOpacity() const noexcept;

    // Moves the opacity toward the goal by the seconds of the frame, once in each frame.
    void ease(const Frame& frame, float goal);

    static void checkTarget(const Target& value);

    const Camera3D& camera;
    Target target;
    Options options;
    float visibility = 1.0F;
    std::optional<float> opacity;
    std::uint64_t easedFrame = 0;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Anchor3D::Occlusion> {
    using Value = haylen::graphics3d::Anchor3D::Occlusion;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"none", Value::None}, {"hide", Value::Hide}, {"fade", Value::Fade}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
