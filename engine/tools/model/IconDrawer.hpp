#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::tools::model {

// Draws one picture of the icon of an app, in the size and the shape that a platform asks for, from the pictures that `icon` of `haylen.json` names: a color, a picture that covers it and the icon in its middle, whose corners it rounds. Every pixel averages the light of what it covers, so a small icon keeps the colors and the edges of the large one, and an SVG document draws at the size it takes.
class IconDrawer final {
  public:
    // The size of the picture and the place and the shape of the icon in it. The type `IconDrawing` of the type registry describes them.
    struct Options {
        int width = kSmallestSource;
        int height = kSmallestSource;
        // The share of the shorter side of the picture that the icon takes.
        double share = 1.0;
        // The radius of the corners of the icon, as a share of its side.
        double corner = 0.0;
        // Paints the shape of the icon white, for a system that colors it.
        bool silhouette = false;

        static void describe(core::TypeBuilder<Options>& type);
    };

    // What the picture shows, from the bottom to the top.
    struct Request {
        std::optional<math::Color> color;
        std::filesystem::path cover;
        std::filesystem::path icon;
        Options options;
    };

    // The shortest side of an icon that holds the detail of the largest one of every platform.
    static constexpr int kSmallestSource = 1024;

    // Draws the picture. Throws `std::runtime_error` with a sentence that names the file for a file that is no image, an icon that is not square and an icon smaller than `kSmallestSource` that is no SVG document.
    [[nodiscard]] static graphics::Image draw(const Request& request);

  private:
    // The light of a picture as four floats for each pixel, its colors multiplied by their alpha.
    struct Light {
        int width = 0;
        int height = 0;
        std::vector<float> values;
    };

    // The part of a source that each pixel along one side averages, with the weight of each of its pixels.
    struct Span {
        int first = 0;
        std::vector<float> weights;
    };

    // The reach of the filter in pixels of the smaller of both sizes.
    static constexpr double kReach = 2.0;
    static constexpr std::size_t kChannels = 4;

    [[nodiscard]] static graphics::Image read(const std::filesystem::path& file, int side);
    [[nodiscard]] static Light toLight(const graphics::Image& image);
    [[nodiscard]] static Light resize(const Light& source, int width, int height);
    [[nodiscard]] static std::vector<Span> getSpans(int from, int to);
    [[nodiscard]] static double weigh(double distance) noexcept;
    static void compose(Light& canvas, const Light& layer, int left, int top, bool white) noexcept;
    static void roundCorners(Light& icon, double corner) noexcept;
    [[nodiscard]] static graphics::Image toImage(const Light& light);
};

} // namespace haylen::tools::model
