#pragma once

#include <string>

#include "3d/graphics/ViewFace3D.hpp"
#include "haylen/3d/graphics/SvgExport3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Writes the text of an SVG image from the faces of a view in the order they draw. Opaque faces of one color that follow each other share one path, so the file stays small.
class SvgWriter3D final {
  public:
    // The projection takes the space of the camera to the clip space of the image.
    SvgWriter3D(const SvgExport3D& settings, const math::Mat4& matrix);

    // The place of a point of the space of the camera in the image, whose rows run down.
    [[nodiscard]] static math::Vec2 project(const math::Mat4& projection, const SvgExport3D& options, math::Vec3 point) noexcept;

    void add(const ViewFace3D& face);

    // Closes the image and returns its text.
    [[nodiscard]] std::string finish();

  private:
    // The width of the line in its own color that closes the hairline between two faces beside each other, which the smooth edges of both would leave.
    static constexpr float kSeam = 0.75F;

    void addPoint(std::string& target, char command, math::Vec3 point) const;
    static void addNumber(std::string& target, float value);
    [[nodiscard]] static std::string getColor(const math::Color& color);

    // Writes the path of the faces that wait for one more of their color.
    void flush();

    SvgExport3D options{};
    math::Mat4 projection{};
    std::string text;
    std::string path;
    std::string fill;
    float opacity = 1.0F;
};

} // namespace haylen::graphics3d
