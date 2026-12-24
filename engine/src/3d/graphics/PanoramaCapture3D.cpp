#include "3d/graphics/PanoramaCapture3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Rect2D.hpp"
#include "math/Panorama3D.hpp"

namespace haylen::graphics3d {

// The captures of the views run one after another, so their images arrive in order and the last one starts the resampling.
void PanoramaCapture3D::start(Renderer3D& renderer, core::JobSystem& jobs, std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, const Renderer3D::PanoramaOptions& options, Renderer3D::CaptureCallback done, core::Lifetime owner) {
    if (!world) {
        throw std::invalid_argument("A panorama of a 3D view needs a render world to draw.");
    }

    checkOptions(camera, options);
    auto job = std::make_shared<Job>();
    job->options = options;
    job->stereo = camera.stereo.has_value();
    job->swapEyes = camera.stereo && camera.stereo->swapEyes;
    job->encodes = camera.outputColorSpace != graphics::Texture::ColorSpace::Linear;
    planParts(*job, camera.stereo ? camera.stereo->eyeSeparation : 0.0F);
    describe(*job, camera);
    fillTables(*job);
    job->done = owner.guard(std::move(done));
    for (std::size_t index = 0; index < job->parts.size(); ++index) {
        const Part& part = job->parts[index];
        const Camera3D view = makeCamera(camera, part);
        // clang-format off
        renderer.capture(world, view, {.width = part.width, .height = part.height}, [job, &jobs, index, owner](core::Result<Renderer3D::Capture> drawn) {
            takePart(job, jobs, index, std::move(drawn), owner);
        }, owner);
        // clang-format on
    }
}

void PanoramaCapture3D::checkOptions(const Camera3D& camera, const Renderer3D::PanoramaOptions& options) {
    const bool cube = options.layout == Renderer3D::PanoramaLayout::Cube;
    const int most = graphics::Image::kMaxSide / (cube ? 6 : 2);
    if (options.size < 1 || options.size > most) {
        throw std::invalid_argument(std::format("The size of a panorama must be from 1 to {} pixels, so its image stays within {} pixels on a side.", most, graphics::Image::kMaxSide));
    }

    if (camera.stereo) {
        camera.stereo->check();
    }

    if (camera.obliquePlane) {
        throw std::invalid_argument("A panorama looks in every direction, so its camera takes no oblique plane.");
    }

    if (camera.clear == Camera3D::Clear::Image) {
        throw std::invalid_argument("A panorama looks in every direction, so its camera clears to a color instead of a background image, which fits one view.");
    }
}

// One eye takes the six faces of a cube, each a right angle wide plus the margin. Each eye of a stereo camera takes the slices around the horizon, apart from the middle by half the eye separation to the left or the right of the middle of each slice, up to past the latitude where the faces straight up and down take over, and both share those two faces. The views draw as many pixels for each angle as the panorama holds at its middle.
void PanoramaCapture3D::planParts(Job& job, float separation) {
    const int size = job.options.size;
    const bool cube = job.options.layout == Renderer3D::PanoramaLayout::Cube;
    const int margin = Renderer3D::kPanoramaMargin;
    const int face = cube ? size : std::max(1, (size + 1) / 2);
    const int faceSide = face + 2 * margin;
    const float faceFocal = static_cast<float>(face) * 0.5F;
    const auto addFace = [&job, faceSide, faceFocal](math::Vec3 forward, math::Vec3 up) { job.parts.push_back(makePart(forward, up, math::Vec3{}, faceSide, faceSide, faceFocal)); };
    if (!job.stereo) {
        addFace(math::Vec3{1.0F, 0.0F, 0.0F}, math::Vec3::up());
        addFace(math::Vec3{-1.0F, 0.0F, 0.0F}, math::Vec3::up());
        addFace(math::Vec3::up(), math::Vec3{0.0F, 0.0F, 1.0F});
        addFace(-math::Vec3::up(), math::Vec3{0.0F, 0.0F, -1.0F});
        addFace(math::Vec3{0.0F, 0.0F, 1.0F}, math::Vec3::up());
        addFace(math::Vec3{0.0F, 0.0F, -1.0F}, math::Vec3::up());
        return;
    }

    const int slices = Renderer3D::kPanoramaSlices;
    const float step = math::Math::kTau / static_cast<float>(slices);
    const float focal = cube ? static_cast<float>(size) * 0.5F : static_cast<float>(size) / math::Math::kPi;
    const float halfAcross = std::tan(step * 0.5F);
    const float halfDown = std::tan(kBlendEnd) / std::cos(step * 0.5F);
    const int width = 2 * static_cast<int>(std::ceil(halfAcross * focal)) + 2 * margin;
    const int height = 2 * static_cast<int>(std::ceil(halfDown * focal)) + 2 * margin;
    for (const float side : {-0.5F, 0.5F}) {
        for (int slice = 0; slice < slices; ++slice) {
            const float azimuth = step * static_cast<float>(slice);
            const math::Vec3 forward{std::sin(azimuth), 0.0F, -std::cos(azimuth)};
            const math::Vec3 right{std::cos(azimuth), 0.0F, std::sin(azimuth)};
            job.parts.push_back(makePart(forward, math::Vec3::up(), right * (side * separation), width, height, focal));
        }
    }

    addFace(math::Vec3::up(), math::Vec3{0.0F, 0.0F, 1.0F});
    addFace(-math::Vec3::up(), math::Vec3{0.0F, 0.0F, -1.0F});
}

// The turn of a view looks along `forward` with its up axis along `up`, whose right axis follows the right hand.
PanoramaCapture3D::Part PanoramaCapture3D::makePart(math::Vec3 forward, math::Vec3 up, math::Vec3 offset, int width, int height, float focal) {
    const math::Vec3 right = math::Vec3::cross(forward, up);
    const math::Quat rotation = math::Quat::fromMatrix(math::Mat3::fromColumns(right, up, -forward));
    return {.rotation = rotation, .inverse = rotation.getInverse(), .offset = offset, .width = width, .height = height, .focal = focal, .image = {}};
}

// A view of the panorama is the camera turned and moved to the view, with a frustum projection whose edges meet the pixels of the view, and draws one view without the automatic exposure, the viewport and the scissor of the camera.
Camera3D PanoramaCapture3D::makeCamera(const Camera3D& camera, const Part& part) {
    const math::Quat orientation = camera.getOrientation();
    const float halfWidth = std::atan(static_cast<float>(part.width) * 0.5F / part.focal);
    const float halfHeight = std::atan(static_cast<float>(part.height) * 0.5F / part.focal);
    Camera3D view = camera;
    view.projection = Camera3D::Projection::Frustum;
    view.edges = {.left = -halfWidth, .right = halfWidth, .bottom = -halfHeight, .top = halfHeight};
    view.position = camera.position + orientation.rotate(part.offset);
    view.rotation = orientation * part.rotation;
    view.stereo.reset();
    view.autoExposure.reset();
    view.viewport = math::Rect2D{0.0F, 0.0F, 1.0F, 1.0F};
    view.scissor.reset();
    return view;
}

void PanoramaCapture3D::describe(Job& job, const Camera3D& camera) {
    if (camera.autoExposure) {
        job.changes.emplace_back("The panorama keeps the exposure of the camera without its automatic exposure, so every direction shows the same light.");
    }

    if (camera.viewport != math::Rect2D{0.0F, 0.0F, 1.0F, 1.0F} || camera.scissor) {
        job.changes.emplace_back("The panorama draws every direction around the camera, without its viewport and its scissor.");
    }

    if (!camera.effects.empty() || !camera.post.effects.empty() || !camera.antialiasing.empty()) {
        job.changes.push_back(std::format("Each view of the panorama draws {} pixels past its part, so an effect that reads farther than that may show a seam where two views meet.", Renderer3D::kPanoramaMargin));
    }

    if (job.stereo) {
        job.changes.emplace_back("The views straight up and down stand between the eyes, so the depth of the stereo panorama fades out above and below 55 degrees.");
    }
}

// The tables take the colors of the images, encoded with the curve of sRGB, into linear light, where the samples mix, and back.
void PanoramaCapture3D::fillTables(Job& job) {
    for (std::size_t value = 0; value < job.decode.size(); ++value) {
        const float encoded = static_cast<float>(value) / 255.0F;
        job.decode[value] = math::Color{encoded, encoded, encoded, 1.0F}.getLinear().r;
    }

    job.encode.resize(kEncodeSteps);
    for (std::size_t step = 0; step < kEncodeSteps; ++step) {
        const float linear = static_cast<float>(step) / static_cast<float>(kEncodeSteps - 1);
        const float encoded = math::Color::fromLinear({linear, linear, linear, 1.0F}).r;
        job.encode[step] = static_cast<std::uint8_t>(std::lround(std::clamp(encoded, 0.0F, 1.0F) * 255.0F));
    }
}

// A capture that failed ends the panorama with its failure, and the later ones land on nothing.
void PanoramaCapture3D::takePart(const std::shared_ptr<Job>& job, core::JobSystem& jobs, std::size_t index, core::Result<Renderer3D::Capture> drawn, const core::Lifetime& owner) {
    if (job->failed) {
        return;
    }

    if (!drawn.isOk()) {
        job->failed = true;
        job->done(std::move(drawn));
        return;
    }

    Renderer3D::Capture capture = std::move(drawn).getValue();
    if (index == 0) {
        job->changes.insert(job->changes.begin(), std::make_move_iterator(capture.changes.begin()), std::make_move_iterator(capture.changes.end()));
    }

    job->tiles += capture.tiles;
    job->parts[index].image = std::move(capture.image);
    ++job->drawn;
    if (job->drawn < job->parts.size()) {
        return;
    }

    // clang-format off
    jobs.run([job, &jobs] {
        return resample(*job, jobs);
    }, [job](core::Result<graphics::Image> image) {
        if (!image.isOk()) {
            job->done(std::move(image).getFailure());
            return;
        }

        job->done(Renderer3D::Capture{.image = std::move(image).getValue(), .tiles = job->tiles, .changes = std::move(job->changes)});
    }, {.owner = owner});
    // clang-format on
}

// The rows of the image resample in parallel, the eye that takes the upper half first.
graphics::Image PanoramaCapture3D::resample(const Job& job, core::JobSystem& jobs) {
    const int size = job.options.size;
    const bool cube = job.options.layout == Renderer3D::PanoramaLayout::Cube;
    const int width = size * (cube ? 6 : 2);
    const int eyes = job.stereo ? 2 : 1;
    graphics::Image image(width, size * eyes);
    const std::span<std::uint8_t> pixels = image.getWritablePixels();

    // clang-format off
    jobs.parallelFor(0, static_cast<std::size_t>(size * eyes), 8, [&job, &pixels, width, size](std::size_t begin, std::size_t end) {
        for (std::size_t line = begin; line < end; ++line) {
            const int row = static_cast<int>(line) % size;
            const int upper = static_cast<int>(line) / size;
            const int eye = job.swapEyes ? 1 - upper : upper;
            for (int column = 0; column < width; ++column) {
                const Color color = sample(job, eye, getDirection(job, column, row));
                std::uint8_t* pixel = pixels.data() + (line * static_cast<std::size_t>(width) + static_cast<std::size_t>(column)) * 4U;
                for (std::size_t channel = 0; channel < 3; ++channel) {
                    const float value = std::clamp(color[channel], 0.0F, 1.0F);
                    pixel[channel] = job.encodes ? job.encode[static_cast<std::size_t>(std::lround(value * static_cast<float>(kEncodeSteps - 1)))] : static_cast<std::uint8_t>(std::lround(value * 255.0F));
                }

                pixel[3] = static_cast<std::uint8_t>(std::lround(std::clamp(color[3], 0.0F, 1.0F) * 255.0F));
            }
        }
    });
    // clang-format on

    return image;
}

math::Vec3 PanoramaCapture3D::getDirection(const Job& job, int column, int row) {
    const int size = job.options.size;
    const auto side = static_cast<float>(size);
    if (job.options.layout == Renderer3D::PanoramaLayout::Cube) {
        const int face = column / size;
        const float u = 2.0F * (static_cast<float>(column % size) + 0.5F) / side - 1.0F;
        const float v = 2.0F * (static_cast<float>(row) + 0.5F) / side - 1.0F;
        return math::Panorama3D::getCubeDirection(face, u, v);
    }

    const double across = (static_cast<double>(column) + 0.5) / (2.0 * static_cast<double>(size));
    const double down = (static_cast<double>(row) + 0.5) / static_cast<double>(size);
    return math::Panorama3D::getEquirectangularDirection(across, down);
}

// One eye reads the face of the axis that the direction runs along most. An eye of a stereo panorama reads the slice whose middle lies nearest the direction around the horizon, blends into the face straight up or down from the start latitude and reads that face alone past the end latitude.
PanoramaCapture3D::Color PanoramaCapture3D::sample(const Job& job, int eye, math::Vec3 direction) {
    const math::Vec3 unit = direction.getNormalized();
    if (!job.stereo) {
        const math::Vec3 size{std::abs(unit.x), std::abs(unit.y), std::abs(unit.z)};
        std::size_t face = unit.z > 0.0F ? 4U : 5U;
        if (size.x >= size.y && size.x >= size.z) {
            face = unit.x > 0.0F ? 0U : 1U;
        } else if (size.y >= size.z) {
            face = unit.y > 0.0F ? 2U : 3U;
        }

        return samplePart(job, job.parts[face], unit);
    }

    const auto slices = static_cast<std::size_t>(Renderer3D::kPanoramaSlices);
    const Part& cap = job.parts[2U * slices + (unit.y > 0.0F ? 0U : 1U)];
    const float latitude = std::abs(std::asin(std::clamp(unit.y, -1.0F, 1.0F)));
    if (latitude >= kBlendEnd) {
        return samplePart(job, cap, unit);
    }

    const float step = math::Math::kTau / static_cast<float>(slices);
    const auto nearest = static_cast<long>(std::lround(std::atan2(unit.x, -unit.z) / step));
    const auto count = static_cast<long>(slices);
    const auto slice = static_cast<std::size_t>(((nearest % count) + count) % count);
    const Color around = samplePart(job, job.parts[static_cast<std::size_t>(eye) * slices + slice], unit);
    if (latitude <= kBlendStart) {
        return around;
    }

    const float share = (latitude - kBlendStart) / (kBlendEnd - kBlendStart);
    const Color above = samplePart(job, cap, unit);
    Color mixed{};
    for (std::size_t channel = 0; channel < mixed.size(); ++channel) {
        mixed[channel] = around[channel] + (above[channel] - around[channel]) * share;
    }

    return mixed;
}

// The direction lands on the view through its projection, at the middle of its pixels, and the four pixels around it mix by their distance, clamped to the edges of the view.
PanoramaCapture3D::Color PanoramaCapture3D::samplePart(const Job& job, const Part& part, math::Vec3 direction) {
    const math::Vec3 local = part.inverse.rotate(direction);
    if (!(local.z < 0.0F)) {
        return {};
    }

    const float x = local.x / -local.z * part.focal + static_cast<float>(part.width) * 0.5F - 0.5F;
    const float y = -local.y / -local.z * part.focal + static_cast<float>(part.height) * 0.5F - 0.5F;
    const float left = std::floor(x);
    const float top = std::floor(y);
    const float acrossShare = x - left;
    const float downShare = y - top;
    const auto column = static_cast<int>(left);
    const auto row = static_cast<int>(top);
    const Color upperLeft = fetch(job, part.image, column, row);
    const Color upperRight = fetch(job, part.image, column + 1, row);
    const Color lowerLeft = fetch(job, part.image, column, row + 1);
    const Color lowerRight = fetch(job, part.image, column + 1, row + 1);
    Color mixed{};
    for (std::size_t channel = 0; channel < mixed.size(); ++channel) {
        const float upper = upperLeft[channel] + (upperRight[channel] - upperLeft[channel]) * acrossShare;
        const float lower = lowerLeft[channel] + (lowerRight[channel] - lowerLeft[channel]) * acrossShare;
        mixed[channel] = upper + (lower - upper) * downShare;
    }

    return mixed;
}

PanoramaCapture3D::Color PanoramaCapture3D::fetch(const Job& job, const graphics::Image& image, int x, int y) {
    const int column = std::clamp(x, 0, image.getWidth() - 1);
    const int row = std::clamp(y, 0, image.getHeight() - 1);
    const std::span<const std::uint8_t> pixels = image.getPixels();
    const std::size_t first = (static_cast<std::size_t>(row) * static_cast<std::size_t>(image.getWidth()) + static_cast<std::size_t>(column)) * 4U;
    const auto channel = [&job, &pixels, first](std::size_t index) { return job.encodes ? job.decode[pixels[first + index]] : static_cast<float>(pixels[first + index]) / 255.0F; };
    return {channel(0), channel(1), channel(2), static_cast<float>(pixels[first + 3]) / 255.0F};
}

} // namespace haylen::graphics3d
