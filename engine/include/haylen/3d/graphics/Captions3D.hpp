#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

class GuiPanels3D;

// The captions of what is heard in a world, such as the lines of its characters, on cards of the theme of the UI, so they follow its fonts, its text scale and its contrast. They hold their place before the head of the viewer or over a point of the world, face the viewer and keep the size at which they read well at any distance. Before the head, they stay under the middle of the sight: a view on the screen keeps them still, and in a headset they wait while the head turns a little and then glide back, or follow at once where the system asks for reduced motion. Several captions stack, the newest at the bottom, and each one leaves when its time ends. `Graphics3DPlugin::createCaptions` makes them, and they show once `RenderWorld3D::addPart` adds them to a world, for the first view of each frame that sees their layers.
class Captions3D final : public RenderWorld3D::Part {
  public:
    enum class Placement : std::uint8_t {
        Head,
        World,
    };

    // The captions that show at once, of which the oldest leaves for a new one, and the characters that a person reads in a second, which give a caption its time when it names none, within the bounds in seconds.
    static constexpr std::size_t kMaxShown = 3;
    static constexpr float kReadingSpeed = 15.0F;
    static constexpr float kLeastDuration = 1.5F;
    static constexpr float kMostDuration = 8.0F;

    // The point of the world is the middle of the lower edge of the captions of the placement `World`. Before the head, that edge lies `distance` meters away and `elevation` radians under the middle of the sight, or as low as the view shows it. The captions span `width` radians at most, wait until the head turned more than `slack` radians away from them and take about `followTime` seconds to come back. Things of the world in front of them hide them only with `depthTest`.
    struct Options {
        Placement placement = Placement::Head;
        math::Vec3 point{};
        float distance = 2.0F;
        float elevation = 0.35F;
        float width = 0.75F;
        float slack = 0.25F;
        float followTime = 0.4F;
        bool depthTest = false;
        std::uint32_t layers = 0xFFFFFFFFU;
        bool visible = true;

        // Throws `std::invalid_argument` for a point that is not finite, a distance that is not above 0, an elevation past a quarter turn, a width outside 0.1 to 2 radians, and a slack or a time to follow below 0.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // What a caption says and who says it, each a string or a translation of the catalog as the texts of the UI, and the seconds it shows: as long as its text takes to read without a duration, and until the app removes it for 0.
    struct Caption {
        core::Json text;
        core::Json speaker = nullptr;
        std::optional<float> duration{};
    };

    // Throws as `Options::check` does, and `std::logic_error` once the plugin stopped. The captions end with the owner.
    Captions3D(std::shared_ptr<GuiPanels3D> sharedPanels, const Options& value, core::Lifetime owner);
    ~Captions3D() override;

    // Shows a caption under those that show and returns its number, which `remove` takes. Throws `std::invalid_argument` for a caption without a text, a text that the UI does not read and a duration that is not a finite number of 0 or more, and `std::logic_error` once the plugin stopped.
    std::uint64_t show(const Caption& caption);

    // Takes a caption away before its time ends, and returns whether it still showed.
    bool remove(std::uint64_t caption);
    void clear();

    // The captions whose time did not end.
    [[nodiscard]] std::size_t getCount() const noexcept;

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);
    void setPoint(math::Vec3 value);

    [[nodiscard]] bool owns(MeshInstance3D instance) const noexcept override;
    void see(const RenderWorld3D::View& view) override;
    void prepare(RenderWorld3D& world) override;
    void shiftOrigin(const math::DVec3& offset) override;
    void leave(RenderWorld3D& world) noexcept override;

  private:
    struct State;

    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Captions3D::Placement> : EnumTable<haylen::graphics3d::Captions3D::Placement> {
    static constexpr std::array<Entry, 2> kNames{{{"head", Value::Head}, {"world", Value::World}}};
};

} // namespace haylen::core
