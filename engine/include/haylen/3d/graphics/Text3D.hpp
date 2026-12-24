#pragma once

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/graphics/Billboard3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/TextPath3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/ColorRun.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/Style.hpp"

namespace haylen::graphics3d {

class BillboardKit3D;

// Text in the world: a sign on a wall, a name over a character or words along a curve, laid out by the same fonts, styles and markup as the text of 2D, sharp at any distance through the distance fields of its fonts, with their outlines, shadows, glows, gradients, emoji and inline images. `Graphics3DPlugin::createText` makes one, and it shows once `RenderWorld3D::addPart` adds it to a world. Its sizes are pixels, which its `Billboard3D` turns into meters or points of the screen.
class Text3D final : public RenderWorld3D::Part {
  public:
    // Plain text in the family, or the default one, and its style with the colors of its ranges, or a rich text, which takes the place of them and which the app updates and reveals as it does in 2D. The anchor is the point of the block of the text that lies at the origin of the transform, from the top left at 0 to the bottom right at 1. A path bends the text along a curve of its space, where the anchor has no say and the text does not turn toward the camera. The color multiplies every color of the text. A text of a screen size grows with the text size of the system, as the text of the UI does, unless `followsTextScale` is off, and while the person asked the system for more contrast every letter takes an outline of black or white that stands out from its color, unless `followsContrast` is off. Only fonts with a distance field draw outlines.
    struct Options {
        std::string text{};
        std::shared_ptr<text::FontFamily> family{};
        text::Style style{};
        std::vector<text::ColorRun> colors{};
        std::shared_ptr<text::RichText> richText{};
        std::optional<TextPath3D> path{};
        math::Vec2 anchor{0.5F, 0.5F};
        math::Color color = math::Color::white();
        Billboard3D billboard{};
        math::Mat4 transform = math::Mat4::identity();
        bool followsTextScale = true;
        bool followsContrast = true;
    };

    // The family draws a text without one of its own.
    Text3D(std::shared_ptr<BillboardKit3D> sharedKit, std::shared_ptr<text::FontFamily> defaultFamily, Options value);
    ~Text3D() override;

    [[nodiscard]] const Options& getOptions() const noexcept;

    // The setters throw `std::invalid_argument` for a style with an anchor, a rotation, a scale or a pixel snap, which the anchor and the transform of the text take the place of, a path with a billboard that faces the camera or keeps its size on the screen, colors that are out of order or not finite, an anchor or a transform that is not finite and what `Billboard3D::check` refuses, and leave the text as it was.
    void setOptions(Options value);
    void setText(std::string value);
    void setTransform(const math::Mat4& value);
    void setColor(math::Color value);

    // The width and the height of the block of the text in meters before its transform, or in points of the screen for a billboard of a screen size, grown with the text size of the system where the text follows it.
    [[nodiscard]] math::Vec2 getSize();

    [[nodiscard]] bool owns(MeshInstance3D instance) const noexcept override;
    [[nodiscard]] std::optional<RenderWorld3D::Hit> raycast(const RenderWorld3D& world, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) const override;
    [[nodiscard]] std::optional<MeshInstance3D> findInside(const RenderWorld3D& world, const math::Frustum3D& frustum, const RenderWorld3D::FrustumOptions& options) const override;
    void prepare(RenderWorld3D& world) override;
    void shiftOrigin(const math::DVec3& offset) override;
    void leave(RenderWorld3D& world) noexcept override;

  private:
    struct State;

    static void check(const Options& value);
    static void checkColors(const text::Style& style, std::span<const text::ColorRun> runs);

    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d
