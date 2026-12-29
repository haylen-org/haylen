#include "model/IconDrawer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "haylen/graphics/VectorFormats.hpp"
#include "haylen/graphics/VectorImage.hpp"

namespace haylen::tools::model {

void IconDrawer::Options::describe(core::TypeBuilder<Options>& type) {
    const core::TypeDescriptor::Range side{.min = 1.0, .max = graphics::Image::kMaxSide, .step = 1.0};
    type.name("IconDrawing");
    type.field<&Options::width>("width", {.flags = {.serialize = true, .inspect = true}, .range = side, .unit = "pixels", .hint = "The width of the picture."});
    type.field<&Options::height>("height", {.flags = {.serialize = true, .inspect = true}, .range = side, .unit = "pixels", .hint = "The height of the picture."});
    type.field<&Options::share>("share", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 0.0, .max = 1.0}, .hint = "The share of the shorter side of the picture that the icon takes."});
    type.field<&Options::corner>("corner", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 0.0, .max = 0.5}, .hint = "The radius of the corners of the icon, as a share of its side."});
    type.field<&Options::silhouette>("silhouette", {.flags = {.serialize = true, .inspect = true}, .hint = "Paints the shape of the icon white."});
    type.defaults();
}

graphics::Image IconDrawer::draw(const Request& request) {
    const Options& options = request.options;
    Light canvas{.width = options.width, .height = options.height, .values = {}};
    canvas.values.resize(static_cast<std::size_t>(options.width) * static_cast<std::size_t>(options.height) * kChannels);

    if (request.color) {
        const math::Color light = request.color->getLinear();
        const std::array channels{light.r * light.a, light.g * light.a, light.b * light.a, light.a};
        for (std::size_t index = 0; index < canvas.values.size(); ++index) {
            canvas.values[index] = channels[index % kChannels];
        }
    }

    if (!request.cover.empty()) {
        const int side = std::max(options.width, options.height);
        const Light cover = resize(toLight(read(request.cover, side)), side, side);
        compose(canvas, cover, (options.width - side) / 2, (options.height - side) / 2, false);
    }

    if (!request.icon.empty()) {
        const int side = std::max(1, static_cast<int>(std::lround(std::min(options.width, options.height) * options.share)));
        Light icon = resize(toLight(read(request.icon, side)), side, side);
        if (options.corner > 0.0) {
            roundCorners(icon, options.corner);
        }

        compose(canvas, icon, (options.width - side) / 2, (options.height - side) / 2, options.silhouette);
    }

    return toImage(canvas);
}

// An SVG document rasterizes at the side that the picture takes, and any other image decodes at its own size.
graphics::Image IconDrawer::read(const std::filesystem::path& file, int side) {
    const std::string name = file.generic_string();
    std::ifstream stream(file, std::ios::binary);
    if (!stream) {
        throw std::runtime_error(std::format("The icon \"{}\" could not be read.", name));
    }

    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    if (graphics::Image::recognizes(bytes)) {
        graphics::Image image = graphics::Image::decode(bytes, graphics::Image::kMaxSide, name);
        if (image.getWidth() != image.getHeight() || image.getWidth() < kSmallestSource) {
            throw std::runtime_error(std::format("The icon \"{}\" is {} by {} pixels. An icon is a square of at least {} pixels on a side, or an SVG document.", name, image.getWidth(), image.getHeight(), kSmallestSource));
        }

        return image;
    }

    const graphics::VectorImage document = graphics::VectorFormats().open(bytes, name);
    const math::Vec2 size = document.getSize();
    if (std::abs(size.x - size.y) > size.x * 1e-3F) {
        throw std::runtime_error(std::format("The icon \"{}\" is {} by {} units. An icon is a square, so give the document a view box as wide as it is high.", name, size.x, size.y));
    }

    return document.rasterize(static_cast<float>(side) / size.x);
}

IconDrawer::Light IconDrawer::toLight(const graphics::Image& image) {
    Light light{.width = image.getWidth(), .height = image.getHeight(), .values = {}};
    light.values.reserve(image.getPixels().size());
    for (int y = 0; y < light.height; ++y) {
        for (int x = 0; x < light.width; ++x) {
            const math::Color color = image.getPixel(x, y).getLinear();
            light.values.insert(light.values.end(), {color.r * color.a, color.g * color.a, color.b * color.a, color.a});
        }
    }

    return light;
}

// Each side averages alone, first the rows and then the columns.
IconDrawer::Light IconDrawer::resize(const Light& source, int width, int height) {
    if (source.width == width && source.height == height) {
        return source;
    }

    const auto columns = static_cast<std::size_t>(width);
    const std::vector<Span> across = getSpans(source.width, width);
    Light narrowed{.width = width, .height = source.height, .values = std::vector<float>(columns * static_cast<std::size_t>(source.height) * kChannels)};
    for (std::size_t y = 0; y < static_cast<std::size_t>(source.height); ++y) {
        const std::size_t row = y * static_cast<std::size_t>(source.width);
        for (std::size_t x = 0; x < columns; ++x) {
            const Span& span = across[x];
            for (std::size_t index = 0; index < span.weights.size(); ++index) {
                const std::size_t from = (row + static_cast<std::size_t>(span.first) + index) * kChannels;
                for (std::size_t channel = 0; channel < kChannels; ++channel) {
                    narrowed.values[(y * columns + x) * kChannels + channel] += source.values[from + channel] * span.weights[index];
                }
            }
        }
    }

    const std::vector<Span> down = getSpans(source.height, height);
    Light result{.width = width, .height = height, .values = std::vector<float>(columns * static_cast<std::size_t>(height) * kChannels)};
    for (std::size_t y = 0; y < static_cast<std::size_t>(height); ++y) {
        const Span& span = down[y];
        for (std::size_t index = 0; index < span.weights.size(); ++index) {
            const std::size_t from = (static_cast<std::size_t>(span.first) + index) * columns * kChannels;
            for (std::size_t value = 0; value < columns * kChannels; ++value) {
                result.values[y * columns * kChannels + value] += narrowed.values[from + value] * span.weights[index];
            }
        }
    }

    return result;
}

std::vector<IconDrawer::Span> IconDrawer::getSpans(int from, int to) {
    const double ratio = static_cast<double>(from) / to;
    const double scale = std::max(ratio, 1.0);
    std::vector<Span> spans;
    spans.reserve(static_cast<std::size_t>(to));
    for (int pixel = 0; pixel < to; ++pixel) {
        const double center = (pixel + 0.5) * ratio;
        const int first = std::max(0, static_cast<int>(std::floor(center - kReach * scale)));
        const int last = std::min(from, static_cast<int>(std::ceil(center + kReach * scale)));
        Span span{.first = first, .weights = {}};
        double total = 0.0;
        for (int index = first; index < last; ++index) {
            const double weight = weigh((index + 0.5 - center) / scale);
            total += weight;
            span.weights.push_back(static_cast<float>(weight));
        }

        for (float& weight : span.weights) {
            weight = static_cast<float>(weight / total);
        }

        spans.push_back(std::move(span));
    }

    return spans;
}

// The cubic filter of Mitchell and Netravali with both of its parameters at a third, which keeps edges sharp with hardly any ringing around them.
double IconDrawer::weigh(double distance) noexcept {
    const double x = std::abs(distance);
    if (x < 1.0) {
        return (7.0 * x * x * x - 12.0 * x * x + 16.0 / 3.0) / 6.0;
    }

    if (x < kReach) {
        return (-7.0 / 3.0 * x * x * x + 12.0 * x * x - 20.0 * x + 32.0 / 3.0) / 6.0;
    }

    return 0.0;
}

void IconDrawer::compose(Light& canvas, const Light& layer, int left, int top, bool white) noexcept {
    const int right = std::min(canvas.width, left + layer.width);
    const int bottom = std::min(canvas.height, top + layer.height);
    for (int y = std::max(0, top); y < bottom; ++y) {
        for (int x = std::max(0, left); x < right; ++x) {
            const std::size_t from = (static_cast<std::size_t>(y - top) * static_cast<std::size_t>(layer.width) + static_cast<std::size_t>(x - left)) * kChannels;
            const std::size_t to = (static_cast<std::size_t>(y) * static_cast<std::size_t>(canvas.width) + static_cast<std::size_t>(x)) * kChannels;
            const float alpha = std::clamp(layer.values[from + 3], 0.0F, 1.0F);
            for (std::size_t channel = 0; channel < kChannels; ++channel) {
                const float value = white ? alpha : std::clamp(layer.values[from + channel], 0.0F, alpha);
                canvas.values[to + channel] = value + canvas.values[to + channel] * (1.0F - alpha);
            }
        }
    }
}

// The edge of a corner fades over one pixel by its distance.
void IconDrawer::roundCorners(Light& icon, double corner) noexcept {
    const double half = icon.width / 2.0;
    const double radius = icon.width * corner;
    for (int y = 0; y < icon.height; ++y) {
        for (int x = 0; x < icon.width; ++x) {
            const double across = std::abs(x + 0.5 - half) - (half - radius);
            const double down = std::abs(y + 0.5 - half) - (half - radius);
            if (across <= 0.0 || down <= 0.0) {
                continue;
            }

            const auto coverage = static_cast<float>(std::clamp(radius + 0.5 - std::hypot(across, down), 0.0, 1.0));
            const std::size_t index = (static_cast<std::size_t>(y) * static_cast<std::size_t>(icon.width) + static_cast<std::size_t>(x)) * kChannels;
            for (std::size_t channel = 0; channel < kChannels; ++channel) {
                icon.values[index + channel] *= coverage;
            }
        }
    }
}

graphics::Image IconDrawer::toImage(const Light& light) {
    std::vector<std::uint8_t> bytes;
    bytes.reserve(light.values.size());
    for (std::size_t index = 0; index < light.values.size(); index += kChannels) {
        const float alpha = light.values[index + 3];
        const float share = alpha > 0.0F ? 1.0F / alpha : 0.0F;
        const math::Color color = math::Color::fromLinear({light.values[index] * share, light.values[index + 1] * share, light.values[index + 2] * share, alpha});
        for (const float channel : {color.r, color.g, color.b, color.a}) {
            bytes.push_back(static_cast<std::uint8_t>(std::lround(std::clamp(channel, 0.0F, 1.0F) * 255.0F)));
        }
    }

    return {light.width, light.height, std::move(bytes)};
}

} // namespace haylen::tools::model
