#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/Renderer3DFixture.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/TerrainSurface3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::gpu {

// Draws a flat surface with one layer of a material of 3D at a time on the device of each graphics API, and compares the light of its pixels with the light that the model of the layer gives them, worked out here for the ray of each pixel: the layers of the extensions of glTF, the flakes, and the ways a texture covers a surface beyond its texture coordinates. No case needs a reference image, since the test computes what each pixel holds.
class GpuMaterial3DTest : public test::Renderer3DFixture {
  protected:
    void SetUp() override {
        Renderer3DFixture::SetUp();
        if (!IsSkipped() && !HasFatalFailure()) {
            useLight();
        }
    }

    // The pixels a case of a smooth layer reads: the middle of the view and places toward three of its corners, where the rays of the view lean apart.
    static constexpr std::array<std::array<int, 2>, 4> kPixels{{{32, 32}, {10, 18}, {52, 12}, {44, 54}}};

    // The directions that a reflection takes and their cosines: of the light and the view with the normal, and of the half vector with both.
    struct Reflection {
        math::Vec3 view{};
        math::Vec3 light{};
        math::Vec3 half{};
        float normalLight = 0.0F;
        float normalView = 0.0F;
        float normalHalf = 0.0F;
        float viewHalf = 0.0F;
    };

    using Model = std::function<math::Vec3(const Reflection&)>;

    // The direction that the ray of the middle of a pixel looks along.
    [[nodiscard]] math::Vec3 getRay(int x, int y) const {
        const float reach = std::tan(camera.fieldOfView * 0.5F);
        const float across = (static_cast<float>(x) + 0.5F) / (kSize * 0.5F) - 1.0F;
        const float up = 1.0F - (static_cast<float>(y) + 0.5F) / (kSize * 0.5F);
        return math::Vec3{across * reach, up * reach, -1.0F}.getNormalized();
    }

    // The normal of a surface that faces the camera and turns by the angle around the axis that points up.
    [[nodiscard]] static math::Vec3 getNormal(float turn) {
        return {std::sin(turn), 0.0F, std::cos(turn)};
    }

    // Where the ray of a pixel meets the plane through the origin that turns by the angle, moved back along its normal by the depth.
    [[nodiscard]] math::Vec3 findPoint(int x, int y, float turn, float depth = 0.0F) const {
        const math::Vec3 ray = getRay(x, y);
        const math::Vec3 normal = getNormal(turn);
        const float distance = (-depth - math::Vec3::dot(normal, camera.position)) / math::Vec3::dot(normal, ray);
        return camera.position + ray * distance;
    }

    [[nodiscard]] Reflection getReflection(int x, int y, float turn, math::Vec3 light) const {
        const math::Vec3 normal = getNormal(turn);
        Reflection reflection{.view = getRay(x, y) * -1.0F, .light = light.getNormalized()};
        reflection.half = (reflection.light + reflection.view).getNormalized();
        reflection.normalLight = math::Vec3::dot(normal, reflection.light);
        reflection.normalView = math::Vec3::dot(normal, reflection.view);
        reflection.normalHalf = math::Vec3::dot(normal, reflection.half);
        reflection.viewHalf = math::Vec3::dot(reflection.view, reflection.half);
        return reflection;
    }

    [[nodiscard]] static math::Vec3 getLinear(math::Color color) {
        const math::Color linear = color.getLinear();
        return {linear.r, linear.g, linear.b};
    }

    [[nodiscard]] static math::Vec3 makeGray(float value) {
        return {value, value, value};
    }

    // The distribution of the microfacets of GGX, the visibility of Smith correlated by height and the reflectance of Schlick.
    [[nodiscard]] static float getDistribution(float normalHalf, float alpha) {
        const float spread = normalHalf * normalHalf * (alpha * alpha - 1.0F) + 1.0F;
        return alpha * alpha / (math::Math::kPi * spread * spread);
    }

    [[nodiscard]] static float getVisibility(const Reflection& reflection, float alpha) {
        const float alpha2 = alpha * alpha;
        const float view = reflection.normalLight * std::sqrt(reflection.normalView * reflection.normalView * (1.0F - alpha2) + alpha2);
        const float light = reflection.normalView * std::sqrt(reflection.normalLight * reflection.normalLight * (1.0F - alpha2) + alpha2);
        return 0.5F / (view + light);
    }

    [[nodiscard]] static float getFresnel(float headOn, float grazing, float cosine) {
        return headOn + (grazing - headOn) * std::pow(1.0F - cosine, 5.0F);
    }

    // The highlight of GGX of a roughness, before the reflectance of the surface scales it, for a light whose illuminance is pi.
    [[nodiscard]] static float getHighlight(const Reflection& reflection, float roughness) {
        const float alpha = roughness * roughness;
        return getDistribution(reflection.normalHalf, alpha) * getVisibility(reflection, alpha) * reflection.normalLight * math::Math::kPi;
    }

    // The reflection of the fibers of a sheen of a roughness for each lux of a light, by the cosines of the light, the view and the half vector with the normal.
    [[nodiscard]] static float getSheen(float normalLight, float normalView, float normalHalf, float roughness) {
        const float inverse = 1.0F / (roughness * roughness);
        const float sine2 = std::max(1.0F - normalHalf * normalHalf, 0.0078125F);
        const float distribution = (2.0F + inverse) * std::pow(sine2, inverse * 0.5F) / (2.0F * math::Math::kPi);
        return distribution * normalLight / (4.0F * (normalLight + normalView - normalLight * normalView));
    }

    // The share of the light of an even sky that the fibers of a sheen send toward a view, the integral of their reflection over the hemisphere of the lights.
    [[nodiscard]] static float integrateSheen(float normalView, float roughness) {
        constexpr int kCosines = 256;
        constexpr int kTurns = 128;
        const float viewSine = std::sqrt(1.0F - normalView * normalView);
        double total = 0.0;
        for (int step = 0; step < kCosines; ++step) {
            const float cosine = (static_cast<float>(step) + 0.5F) / kCosines;
            const float sine = std::sqrt(1.0F - cosine * cosine);
            for (int side = 0; side < kTurns; ++side) {
                const float turn = (static_cast<float>(side) + 0.5F) / kTurns * math::Math::kPi;
                const math::Vec3 half = math::Vec3{sine * std::cos(turn) + viewSine, sine * std::sin(turn), cosine + normalView}.getNormalized();
                total += static_cast<double>(getSheen(cosine, normalView, half.z, roughness));
            }
        }
        return static_cast<float>(total / (kCosines * kTurns) * 2.0) * math::Math::kPi;
    }

    // The colors that the light of a path difference in nanometers takes through the sensitivity of the eye, by the fit of the model of thin films that the iridescence of glTF names.
    [[nodiscard]] static math::Vec3 getFilmSensitivity(float difference, float shift) {
        constexpr double kPi = 3.14159265358979323846;
        constexpr std::array<double, 4> kValues{5.4856e-13, 4.4201e-13, 5.2481e-13, 9.7470e-14};
        constexpr std::array<double, 4> kPlaces{1.6810e+06, 1.7953e+06, 2.2084e+06, 2.2399e+06};
        constexpr std::array<double, 4> kSpreads{4.3278e+09, 9.3046e+09, 6.6121e+09, 4.5282e+09};
        const double phase = 2.0 * kPi * static_cast<double>(difference) * 1e-9;
        std::array<double, 4> lobes{};
        for (std::size_t index = 0; index < lobes.size(); ++index) {
            const double wave = std::cos(kPlaces.at(index) * phase + static_cast<double>(shift));
            lobes.at(index) = kValues.at(index) * std::sqrt(2.0 * kPi * kSpreads.at(index)) * wave * std::exp(-phase * phase * kSpreads.at(index)) / 1.0685e-7;
        }

        const double x = lobes[0] + lobes[3];
        const double y = lobes[1];
        const double z = lobes[2];
        return {static_cast<float>(3.2404542 * x - 1.5371385 * y - 0.4985314 * z), static_cast<float>(-0.9692660 * x + 1.8760108 * y + 0.0415560 * z), static_cast<float>(0.0556434 * x - 0.2040259 * y + 1.0572252 * z)};
    }

    // The reflectance of a film of an index of refraction and a thickness in nanometers over a denser dielectric that reflects the share at a head-on view, from the light that the film reflects twice.
    [[nodiscard]] static math::Vec3 getFilmReflectance(float filmIor, float thickness, float cosine, float headOn) {
        const float inner = std::sqrt(1.0F - (1.0F - cosine * cosine) / (filmIor * filmIor));
        const float top = std::pow((filmIor - 1.0F) / (filmIor + 1.0F), 2.0F);
        const float first = getFresnel(top, 1.0F, cosine);
        const float baseIor = (1.0F + std::sqrt(headOn)) / (1.0F - std::sqrt(headOn));
        const float second = getFresnel(std::pow((baseIor - filmIor) / (baseIor + filmIor), 2.0F), 1.0F, inner);
        const float difference = 2.0F * filmIor * thickness * inner;
        const float both = std::sqrt(first * second);
        const float reflected = (1.0F - first) * (1.0F - first) * second / (1.0F - first * second);

        math::Vec3 result = makeGray(first + reflected);
        float order = reflected - (1.0F - first);
        for (int index = 1; index <= 2; ++index) {
            order *= both;
            result = result + getFilmSensitivity(static_cast<float>(index) * difference, static_cast<float>(index) * math::Math::kPi) * (2.0F * order);
        }
        return {std::max(result.x, 0.0F), std::max(result.y, 0.0F), std::max(result.z, 0.0F)};
    }

    // A material whose base neither scatters nor reflects, so a layer over it shows alone.
    [[nodiscard]] static graphics3d::Material3D::Options makeBlack() {
        return {.baseColor = math::Color::black(), .roughness = 1.0F, .specular = 0.0F};
    }

    // Covers the view with the material on a square that turns by the angle, alone in a new world.
    void coverView(const graphics3d::Material3D::Options& options, float turn = 0.0F, float side = 20.0F, math::Vec3 position = {}) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        static_cast<void>(world->add({.mesh = makeQuad(side), .materials = {graphics3d::Material3D::create(options)}, .transform = placedAt(position, math::Quat::fromAxisAngle(math::Vec3::up(), turn))}));
    }

    // Lights the world with a sun that stands along the direction, whose illuminance of pi a white surface that faces it sends back as 1.
    void addSun(math::Vec3 toward) {
        static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = toward.getNormalized() * -1.0F}));
    }

    // Lights the world with an even sky, whose radiance is 1 from every side.
    void addSky() {
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = math::Math::kPi}));
    }

    [[nodiscard]] static math::Vec3 getLight(const graphics::Device::TargetLight& light, int x, int y) {
        const std::size_t first = (static_cast<std::size_t>(y) * static_cast<std::size_t>(light.width) + static_cast<std::size_t>(x)) * 4;
        return {light.values.at(first), light.values.at(first + 1), light.values.at(first + 2)};
    }

    static void expectLight(math::Vec3 actual, math::Vec3 expected, float tolerance, int x, int y, std::string_view what) {
        EXPECT_NEAR(actual.x, expected.x, tolerance + std::abs(expected.x) * 0.015F) << what << ", red at " << x << ", " << y << ".";
        EXPECT_NEAR(actual.y, expected.y, tolerance + std::abs(expected.y) * 0.015F) << what << ", green at " << x << ", " << y << ".";
        EXPECT_NEAR(actual.z, expected.z, tolerance + std::abs(expected.z) * 0.015F) << what << ", blue at " << x << ", " << y << ".";
    }

    // Expects the pixels of the view to hold the light of the model, whose sines, powers and half floats a GPU rounds in its own way.
    void expectModel(std::string_view what, const Model& model, float turn, math::Vec3 light, float tolerance = 0.002F) {
        const graphics::Device::TargetLight read = readLight(3);
        for (const std::array<int, 2>& pixel : kPixels) {
            expectLight(getLight(read, pixel[0], pixel[1]), model(getReflection(pixel[0], pixel[1], turn, light)), tolerance, pixel[0], pixel[1], what);
        }
    }

    // Expects the light that a sun sends back from the material on a square that faces the camera.
    void expectUnderSun(std::string_view what, const graphics3d::Material3D::Options& options, math::Vec3 light, const Model& model) {
        coverView(options);
        addSun(light);
        expectModel(what, model, 0.0F, light);
    }

    // A texture of the texels, from its top row, that repeats without blending them.
    [[nodiscard]] graphics::Texture makeTexels(int width, int height, std::span<const math::Color> texels) {
        graphics::Image image(width, height, math::Color::black());
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                image.setPixel(x, y, texels[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)]);
            }
        }

        graphics::Texture::Options options{.filter = graphics::Texture::Filter::Nearest, .mipmaps = false, .anisotropy = 1, .colorSpace = graphics::Texture::ColorSpace::Srgb};
        options.setWrap(graphics::Texture::Wrap::Repeat);
        return fixture->engine().getGraphics().createTexture(image, options);
    }

    // A texture whose left half is red and whose right half is green.
    [[nodiscard]] graphics::Texture makeSplit() {
        constexpr std::array<math::Color, 2> kTexels{{{1.0F, 0.0F, 0.0F, 1.0F}, {0.0F, 1.0F, 0.0F, 1.0F}}};
        return makeTexels(2, 1, kTexels);
    }

    // An array of one layer with one row of texels, which the maps of a material read.
    [[nodiscard]] graphics::Texture makeMap(std::span<const std::array<std::uint8_t, 4>> texels, int layers = 1) {
        const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(texels)};
        const graphics::Device::TextureData data{.type = Device::TextureType::Array, .width = static_cast<int>(texels.size()) / layers, .height = 1, .layers = layers, .levels = levels};
        graphics::Texture::Options options{.filter = graphics::Texture::Filter::Nearest, .colorSpace = graphics::Texture::ColorSpace::Linear};
        options.setWrap(graphics::Texture::Wrap::Repeat);
        return fixture->engine().getGraphics().createTexture(data, options);
    }

    // A wall that faces the camera, whose second texture coordinates run up it and to the right, so the first texel of two lights its lower half and the second its upper one.
    [[nodiscard]] graphics3d::Mesh3D makeLitWall() {
        constexpr float kHalf = 2.5F;
        graphics3d::MeshData3D wall;
        wall.positions = {{-kHalf, -kHalf, 0.0F}, {kHalf, -kHalf, 0.0F}, {kHalf, kHalf, 0.0F}, {-kHalf, kHalf, 0.0F}};
        wall.normals.assign(4, {0.0F, 0.0F, 1.0F});
        wall.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
        wall.uv1 = {{0.0F, 0.0F}, {0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}};
        wall.indices = {0, 1, 2, 0, 2, 3};
        return graphics3d::Mesh3D::create(fixture->engine().getGraphics(), wall);
    }

    // A map of one texel whose channels hold the level, which reads the same anywhere.
    [[nodiscard]] graphics::Texture makeEvenMap(std::uint8_t level) {
        const std::array<std::array<std::uint8_t, 4>, 1> texel{{{level, level, level, 255}}};
        return makeMap(texel);
    }

    // A layer whose value comes from a map, and the same layer with the value that its channel of the map holds.
    struct Channel {
        std::string_view name;
        graphics3d::Material3D::Options mapped;
        graphics3d::Material3D::Options plain;
    };

    // The four values of the one texel of the maps of the channels.
    static constexpr float kRed = 0.2F;
    static constexpr float kGreen = 0.4F;
    static constexpr float kBlue = 0.6F;
    static constexpr float kAlpha = 0.8F;

    // Expects each layer to look the same with its value from the first layer of a map whose channels all differ as with that value itself, between a sun on each side under a sky, with a white wall behind.
    void expectChannels(std::span<const Channel> channels) {
        const std::array<std::array<std::uint8_t, 4>, 1> texel{{{51, 102, 153, 204}}};
        const graphics::Texture map = makeMap(texel);
        const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit});
        for (const Channel& channel : channels) {
            graphics3d::Material3D::Options mapped = channel.mapped;
            mapped.mapTexture = map;
            std::array<graphics::Device::TargetLight, 2> lights;
            const std::array<const graphics3d::Material3D::Options*, 2> materials{&mapped, &channel.plain};
            for (std::size_t index = 0; index < materials.size(); ++index) {
                coverView(*materials.at(index), 0.3F);
                static_cast<void>(world->add({.mesh = makeQuad(20.0F), .materials = {white}, .transform = placedAt({0.0F, 0.0F, -8.0F})}));
                addSun({0.2F, 0.1F, 1.0F});
                addSun({0.3F, 0.2F, -1.0F});
                addSky();
                lights.at(index) = readLight(3);
            }

            for (const std::array<int, 2>& pixel : kPixels) {
                expectLight(getLight(lights[0], pixel[0], pixel[1]), getLight(lights[1], pixel[0], pixel[1]), 0.002F, pixel[0], pixel[1], channel.name);
            }
        }
    }

    // Hands over the direction, the solid angle and the light of every pixel that a sky of the panorama shows in the six views along the axes, whose pixels lie on those of the faces that the sky bakes into.
    void readPanorama(const graphics::TextureImage& panorama, const std::function<void(math::Vec3, float, math::Vec3)>& take) {
        using Environment = lighting3d::Environment3D;
        constexpr float kQuarter = math::Math::kPi * 0.5F;
        const std::array<math::Quat, 6> turns{math::Quat::identity(), math::Quat::fromAxisAngle(math::Vec3::up(), kQuarter), math::Quat::fromAxisAngle(math::Vec3::up(), 2.0F * kQuarter), math::Quat::fromAxisAngle(math::Vec3::up(), -kQuarter), math::Quat::fromAxisAngle(math::Vec3::right(), kQuarter), math::Quat::fromAxisAngle(math::Vec3::right(), -kQuarter)};
        world = std::make_shared<graphics3d::RenderWorld3D>();
        world->setEnvironment(Environment::create({.sky = Environment::Sky::Panorama, .texture = fixture->engine().getGraphics().createTexture(panorama, {.filter = graphics::Texture::Filter::Linear}), .resolution = kSize}));
        camera.clear = graphics3d::Camera3D::Clear::Environment;
        camera.fieldOfView = kQuarter;
        for (const math::Quat& turn : turns) {
            camera.rotation = turn;
            const graphics::Device::TargetLight light = readLight(3);
            for (int y = 0; y < kSize; ++y) {
                for (int x = 0; x < kSize; ++x) {
                    const math::Vec3 ray = getRay(x, y);
                    const float solidAngle = 4.0F / static_cast<float>(kSize * kSize) * -ray.z * ray.z * ray.z;
                    take(turn.rotate(ray), solidAngle, getLight(light, x, y));
                }
            }
        }
    }

    [[nodiscard]] static float getFraction(float value) {
        return value - std::floor(value);
    }

    // The color of the split texture along its first coordinate.
    [[nodiscard]] static math::Vec3 readSplit(float coordinate) {
        return getFraction(coordinate) < 0.5F ? math::Vec3{1.0F, 0.0F, 0.0F} : math::Vec3{0.0F, 1.0F, 0.0F};
    }

    // Whether a coordinate lies farther than the margin from both edges between the halves of the split texture, where the rounding of a GPU never picks the other half.
    [[nodiscard]] static bool isClearOfSplit(float coordinate) {
        constexpr float kMargin = 0.01F;
        const float place = getFraction(coordinate * 2.0F) * 0.5F;
        return place > kMargin && place < 0.5F - kMargin;
    }

    // A read of stochastic tiling: the place of a corner of the triangle that holds the point, and its share of the blend.
    struct Tile {
        math::Vec2 place{};
        float share = 0.0F;
    };

    // The shift of a corner of the grid of stochastic tiling, from the hash of its whole coordinates.
    [[nodiscard]] static math::Vec2 getTileShift(int column, int row) {
        std::uint32_t x = static_cast<std::uint32_t>(column) * 1664525U + 2654435769U;
        std::uint32_t y = static_cast<std::uint32_t>(row) * 1013904223U + 40503U;
        x += y * 1597334677U;
        y += x * 3812015801U;
        x = (x ^ (x >> 16U)) * 2246822519U;
        y = (y ^ (y >> 16U)) * 3266489917U;
        x ^= x >> 13U;
        y ^= y >> 13U;
        constexpr float kStep = 1.0F / 16777216.0F;
        return {static_cast<float>(x >> 8U) * kStep, static_cast<float>(y >> 8U) * kStep};
    }

    // The three reads of a point of the texture coordinates, on a grid of triangles whose height spans the square root of 12 parts of a repeat of the texture.
    [[nodiscard]] static std::array<Tile, 3> findTiles(math::Vec2 coordinates) {
        const math::Vec2 point = coordinates * 3.46410162F;
        const math::Vec2 skewed{point.x - 0.57735027F * point.y, 1.15470054F * point.y};
        const int column = static_cast<int>(std::floor(skewed.x));
        const int row = static_cast<int>(std::floor(skewed.y));
        const float across = getFraction(skewed.x);
        const float down = getFraction(skewed.y);
        const float rest = 1.0F - across - down;
        const bool lower = rest > 0.0F;
        const Tile corner{.place = coordinates + (lower ? getTileShift(column, row) : getTileShift(column + 1, row + 1)), .share = std::abs(rest)};
        const Tile above{.place = coordinates + getTileShift(column, row + 1), .share = lower ? down : 1.0F - across};
        const Tile beside{.place = coordinates + getTileShift(column + 1, row), .share = lower ? across : 1.0F - down};
        return {corner, above, beside};
    }

    // The meters that a slab of a thickness and an index of refraction shifts a ray to the side when the ray meets it at the angle, by the law of Snell.
    [[nodiscard]] static float getSlabShift(float thickness, float angle, float ior) {
        const float inside = std::asin(std::sin(angle) / ior);
        return thickness * std::sin(angle - inside) / std::cos(inside);
    }
};

// A clear coat adds a sharper highlight of its own over a rough white wall and takes the light that it reflects from the wall under it, by its strength.
TEST_P(GpuMaterial3DTest, LaysAClearCoatOverTheLightOfASurface) {
    constexpr float kRoughness = 0.4F;
    const math::Vec3 light{0.3F, 0.2F, 1.0F};
    for (const float strength : {0.0F, 0.5F, 1.0F}) {
        const graphics3d::Material3D::Options options{.roughness = 1.0F, .specular = 0.0F, .clearcoat = strength, .clearcoatRoughness = kRoughness};
        // clang-format off
        expectUnderSun("The clear coat", options, light, [strength](const Reflection& reflection) {
            const float cover = 1.0F - strength * getFresnel(0.04F, 1.0F, reflection.normalView);
            const float coat = strength * getFresnel(0.04F, 1.0F, reflection.viewHalf) * getHighlight(reflection, kRoughness);
            return makeGray(reflection.normalLight * cover + coat);
        });
        // clang-format on
    }
}

// The specular layer scales the reflection of a dielectric by its strength at every angle and tints it by its color where the light meets it head-on, and a strength of 0 leaves no reflection.
TEST_P(GpuMaterial3DTest, ScalesAndTintsTheReflectionOfADielectric) {
    constexpr float kRoughness = 0.4F;
    constexpr math::Color kTint{1.0F, 0.7F, 0.3F, 1.0F};
    const math::Vec3 light{0.3F, 0.2F, 1.0F};
    for (const float strength : {0.0F, 0.5F, 1.0F}) {
        const graphics3d::Material3D::Options options{.baseColor = math::Color::black(), .roughness = kRoughness, .specular = strength, .specularColor = kTint};
        // clang-format off
        expectUnderSun("The specular layer", options, light, [strength, tint = getLinear(kTint)](const Reflection& reflection) {
            const float highlight = strength * getHighlight(reflection, kRoughness);
            const math::Vec3 fresnel{getFresnel(0.04F * tint.x, 1.0F, reflection.viewHalf), getFresnel(0.04F * tint.y, 1.0F, reflection.viewHalf), getFresnel(0.04F * tint.z, 1.0F, reflection.viewHalf)};
            return fresnel * highlight;
        });
        // clang-format on
    }
}

// The index of refraction of a dielectric sets how much light it reflects head-on, as much as water, glass and a gem do.
TEST_P(GpuMaterial3DTest, ReflectsADielectricByItsIndexOfRefraction) {
    constexpr float kRoughness = 0.4F;
    const math::Vec3 light{0.3F, 0.2F, 1.0F};
    for (const float ior : {1.33F, 1.5F, 1.8F}) {
        const graphics3d::Material3D::Options options{.baseColor = math::Color::black(), .roughness = kRoughness, .ior = ior};
        const float headOn = std::pow((ior - 1.0F) / (ior + 1.0F), 2.0F);
        // clang-format off
        expectUnderSun("The dielectric", options, light, [headOn](const Reflection& reflection) {
            return makeGray(getFresnel(headOn, 1.0F, reflection.viewHalf) * getHighlight(reflection, kRoughness));
        });
        // clang-format on
    }
}

// A retroreflective surface reflects the light as a surface seen from the other side of its normal, so under a sun to the side of the eye its highlight stands toward the sun, and half the strength mixes both reflections.
TEST_P(GpuMaterial3DTest, SendsTheLightOfARetroreflectiveSurfaceBackTowardIt) {
    constexpr float kRoughness = 0.4F;
    constexpr float kTurn = math::Math::kPi / 6.0F;
    const math::Vec3 light{0.1F, 0.1F, 1.0F};
    const math::Vec3 normal = getNormal(kTurn);
    for (const float strength : {0.0F, 0.5F, 1.0F}) {
        coverView({.baseColor = math::Color::black(), .roughness = kRoughness, .retroreflection = strength}, kTurn);
        addSun(light);
        // clang-format off
        const auto reflect = [](const Reflection& reflection) {
            return getFresnel(0.04F, 1.0F, reflection.viewHalf) * getHighlight(reflection, kRoughness);
        };
        expectModel("The retroreflection", [strength, normal, &reflect](const Reflection& reflection) {
            Reflection back = reflection;
            back.view = normal * (2.0F * reflection.normalView) - reflection.view;
            back.half = (back.light + back.view).getNormalized();
            back.normalHalf = math::Vec3::dot(normal, back.half);
            back.viewHalf = math::Vec3::dot(back.view, back.half);
            return makeGray(std::lerp(reflect(reflection), reflect(back), strength));
        }, kTurn, light);
        // clang-format on
    }
}

// The fibers of a sheen glow in its color under a sun that grazes a black cloth, and under an even sky as much as the integral of their reflection says.
TEST_P(GpuMaterial3DTest, GlowsWithTheFibersOfASheen) {
    constexpr math::Color kColor{1.0F, 0.7F, 0.3F, 1.0F};
    constexpr float kTurn = math::Math::kPi / 3.0F;
    const math::Vec3 color = getLinear(kColor);
    for (const float roughness : {0.3F, 0.5F, 1.0F}) {
        graphics3d::Material3D::Options cloth = makeBlack();
        cloth.sheenColor = kColor;
        cloth.sheenRoughness = roughness;
        // clang-format off
        expectUnderSun("The sheen under a sun", cloth, {0.8F, 0.1F, 0.5F}, [roughness, color](const Reflection& reflection) {
            return color * (math::Math::kPi * getSheen(reflection.normalLight, reflection.normalView, reflection.normalHalf, roughness));
        });

        coverView(cloth, kTurn);
        addSky();
        expectModel("The sheen under a sky", [roughness, color](const Reflection& reflection) {
            return color * integrateSheen(reflection.normalView, roughness);
        }, kTurn, math::Vec3::up(), 0.008F);
        // clang-format on
    }
}

// A white cloth with a white sheen under an even sky sends back exactly the light it takes at any angle, since the cloth under the fibers loses what the fibers reflect.
TEST_P(GpuMaterial3DTest, KeepsTheEnergyOfTheClothUnderASheen) {
    for (const float roughness : {0.3F, 1.0F}) {
        for (const float turn : {0.0F, math::Math::kPi / 3.0F}) {
            coverView({.roughness = 1.0F, .specular = 0.0F, .sheenColor = math::Color::white(), .sheenRoughness = roughness}, turn);
            addSky();
            expectModel("The white cloth", [](const Reflection&) { return makeGray(1.0F); }, turn, math::Vec3::up());
        }
    }
}

// A white dielectric sends back exactly the light it gets from lamps all around it at any roughness and angle, since the light that its reflection takes toward the eye leaves the light that scatters under it the rest: from suns spread evenly over the sky and from a lit wall that spans it.
TEST_P(GpuMaterial3DTest, KeepsTheEnergyOfADielectricUnderLamps) {
    constexpr int kSuns = 512;
    for (const float roughness : {0.5F, 1.0F}) {
        for (const float turn : {0.0F, math::Math::kPi / 3.0F}) {
            const math::Quat facing = math::Quat::fromAxisAngle(math::Vec3::up(), turn);
            coverView({.baseColor = math::Color::white(), .roughness = roughness}, turn);
            for (int index = 0; index < kSuns; ++index) {
                const float height = (static_cast<float>(index) + 0.5F) / kSuns;
                const float side = std::sqrt(1.0F - height * height);
                const float angle = static_cast<float>(index) * math::Math::kPi * (3.0F - std::sqrt(5.0F));
                const math::Vec3 toward = facing.rotate({side * std::cos(angle), side * std::sin(angle), height});
                static_cast<void>(world->addLight({.intensity = 2.0F * math::Math::kPi / kSuns, .direction = toward * -1.0F}));
            }
            expectModel("The white dielectric under suns", [](const Reflection&) { return makeGray(1.0F); }, turn, math::Vec3::up());

            coverView({.baseColor = math::Color::white(), .roughness = roughness}, turn);
            const math::Vec3 normal = getNormal(turn);
            static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Rectangle, .intensity = 1.0F, .position = normal, .direction = normal * -1.0F, .range = 100000.0F, .size = {2000.0F, 2000.0F}, .widthAxis = math::Vec3::up()}));
            expectModel("The white dielectric under a lit wall", [](const Reflection&) { return makeGray(1.0F); }, turn, math::Vec3::up());
        }
    }
}

// A thin film tints the highlight of a dielectric by the colors that its thickness lets interfere at the angle of the view, and half a film mixes them with the plain reflection.
TEST_P(GpuMaterial3DTest, TintsAHighlightWithTheColorsOfAThinFilm) {
    constexpr float kRoughness = 0.4F;
    constexpr float kIor = 1.3F;
    const math::Vec3 light{0.3F, 0.2F, 1.0F};
    for (const float thickness : {250.0F, 500.0F}) {
        for (const float strength : {0.5F, 1.0F}) {
            const graphics3d::Material3D::Options options{.baseColor = math::Color::black(), .roughness = kRoughness, .iridescence = strength, .iridescenceIor = kIor, .iridescenceThicknessMaximum = thickness};
            // clang-format off
            expectUnderSun("The thin film", options, light, [thickness, strength](const Reflection& reflection) {
                const math::Vec3 film = getFilmReflectance(kIor, thickness, reflection.normalView, 0.04F);
                const math::Vec3 plain = makeGray(getFresnel(0.04F, 1.0F, reflection.viewHalf));
                return (plain * (1.0F - strength) + film * strength) * getHighlight(reflection, kRoughness);
            });
            // clang-format on
        }
    }
}

// Anisotropy stretches the highlight along the first texture coordinate, so a light to the side reaches the eye far more than a light above, and a turn of a quarter stretches it along the second.
TEST_P(GpuMaterial3DTest, StretchesAHighlightAlongItsDirection) {
    constexpr float kAcross = 0.4F * 0.4F;
    constexpr float kStrength = 0.8F;
    const float along = kAcross + (1.0F - kAcross) * kStrength * kStrength;
    for (const bool turned : {false, true}) {
        const math::Vec3 stretch = turned ? math::Vec3::up() : math::Vec3::right();
        const math::Vec3 side = turned ? math::Vec3::right() : math::Vec3::up();
        const graphics3d::Material3D::Options options{.baseColor = math::Color::black(), .roughness = 0.4F, .anisotropy = kStrength, .anisotropyRotation = turned ? math::Math::kPi / 2.0F : 0.0F};
        for (const math::Vec3 light : {math::Vec3{0.8F, 0.0F, 1.0F}, math::Vec3{0.0F, 0.8F, 1.0F}}) {
            // clang-format off
            expectUnderSun("The stretched highlight", options, light, [along, stretch, side](const Reflection& reflection) {
                const float halfAlong = math::Vec3::dot(stretch, reflection.half) / along;
                const float halfAcross = math::Vec3::dot(side, reflection.half) / kAcross;
                const float slope = halfAlong * halfAlong + halfAcross * halfAcross + reflection.normalHalf * reflection.normalHalf;
                const float distribution = 1.0F / (math::Math::kPi * along * kAcross * slope * slope);
                const math::Vec3 widenedView{along * math::Vec3::dot(stretch, reflection.view), kAcross * math::Vec3::dot(side, reflection.view), reflection.normalView};
                const math::Vec3 widenedLight{along * math::Vec3::dot(stretch, reflection.light), kAcross * math::Vec3::dot(side, reflection.light), reflection.normalLight};
                const float visibility = 0.5F / (reflection.normalLight * widenedView.getLength() + reflection.normalView * widenedLight.getLength());
                return makeGray(getFresnel(0.04F, 1.0F, reflection.viewHalf) * distribution * visibility * reflection.normalLight * math::Math::kPi);
            });
            // clang-format on
        }
    }
}

// A surface that lets diffuse light through glows in the color of that light under a sun behind it, and keeps the rest of its own light under a sun in front.
TEST_P(GpuMaterial3DTest, GlowsWithTheDiffuseLightThatPassesFromBehind) {
    constexpr float kShare = 0.7F;
    constexpr math::Color kColor{0.3F, 1.0F, 0.6F, 1.0F};
    const math::Vec3 color = getLinear(kColor);
    const graphics3d::Material3D::Options leaf{.roughness = 1.0F, .specular = 0.0F, .diffuseTransmission = kShare, .diffuseTransmissionColor = kColor};
    // clang-format off
    expectUnderSun("The leaf with the sun behind", leaf, {0.3F, 0.2F, -1.0F}, [color](const Reflection& reflection) {
        return color * (kShare * -reflection.normalLight);
    });
    expectUnderSun("The leaf with the sun in front", leaf, {0.3F, 0.2F, 1.0F}, [](const Reflection& reflection) {
        return makeGray((1.0F - kShare) * reflection.normalLight);
    });
    // clang-format on

    // A lit wall behind the leaf that spans its whole sky gives it as much light as a white surface sends back as 1.
    coverView(leaf);
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Rectangle, .intensity = 1.0F, .position = {0.0F, 0.0F, -1.0F}, .direction = {0.0F, 0.0F, 1.0F}, .range = 100000.0F, .size = {2000.0F, 2000.0F}, .widthAxis = math::Vec3::up()}));
    expectModel("The leaf with a lit wall behind", [color](const Reflection&) { return color * kShare; }, 0.0F, math::Vec3::up());
}

// A white scattering surface sends back exactly the light that it gets, from an even sky and from one sun on each side, whether it is a sheet without a thickness or a slab that keeps most of the light on the side where it came in.
TEST_P(GpuMaterial3DTest, KeepsTheEnergyOfAScatteringSurface) {
    for (const float thickness : {0.0F, 0.004F, 0.1F}) {
        for (const float passed : {0.0F, 0.4F}) {
            const graphics3d::Material3D::Options wax{.roughness = 1.0F, .thickness = thickness, .specular = 0.0F, .diffuseTransmission = passed, .subsurface = 1.0F, .subsurfaceRadius = 0.01F};
            coverView(wax);
            addSky();
            expectModel("The wax under the sky", [](const Reflection&) { return makeGray(1.0F); }, 0.0F, math::Vec3::up());

            coverView(wax);
            addSun({0.0F, 0.0F, 1.0F});
            addSun({0.0F, 0.0F, -1.0F});
            expectModel("The wax between two suns", [](const Reflection&) { return makeGray(1.0F); }, 0.0F, math::Vec3::up());
        }
    }
}

// The light that a scattering surface passes on to its other side leaves the light that wanders under it, so both never add up to more than arrives.
TEST_P(GpuMaterial3DTest, KeepsTheLightThatPassesFromWhatScattersUnderASurface) {
    constexpr float kShare = 0.7F;
    // clang-format off
    expectUnderSun("The wax", {.roughness = 1.0F, .thickness = 1.0F, .specular = 0.0F, .diffuseTransmission = kShare, .subsurface = 1.0F, .subsurfaceRadius = 0.01F}, {0.3F, 0.2F, 1.0F}, [](const Reflection& reflection) {
        return makeGray((1.0F - kShare) * reflection.normalLight);
    });
    // clang-format on
}

// The map of each layer gives the layer the channel that glTF names for it, with the maps of colors decoded from sRGB, as the value of that channel itself does.
TEST_P(GpuMaterial3DTest, ReadsTheMapOfEachLayerFromItsChannel) {
    using Map = graphics3d::Material3D::Map;
    constexpr Map kMap{.layer = 0};
    constexpr math::Color kColor{kRed, kGreen, kBlue, 1.0F};
    constexpr math::Color kWhite = math::Color::white();
    // clang-format off
    const std::array<Channel, 12> channels{{
        {.name = "The clear coat in red", .mapped = {.clearcoat = 1.0F, .clearcoatRoughness = 0.3F, .clearcoatMap = kMap}, .plain = {.clearcoat = kRed, .clearcoatRoughness = 0.3F}},
        {.name = "The roughness of the clear coat in green", .mapped = {.clearcoat = 1.0F, .clearcoatRoughness = 1.0F, .clearcoatRoughnessMap = kMap}, .plain = {.clearcoat = 1.0F, .clearcoatRoughness = kGreen}},
        {.name = "The specular layer in alpha", .mapped = {.roughness = 0.4F, .specularMap = kMap}, .plain = {.roughness = 0.4F, .specular = kAlpha}},
        {.name = "The color of the specular layer", .mapped = {.roughness = 0.4F, .specularColorMap = kMap}, .plain = {.roughness = 0.4F, .specularColor = kColor}},
        {.name = "The color of the sheen", .mapped = {.sheenColor = kWhite, .sheenRoughness = 0.5F, .sheenColorMap = kMap}, .plain = {.sheenColor = kColor, .sheenRoughness = 0.5F}},
        {.name = "The roughness of the sheen in alpha", .mapped = {.sheenColor = kWhite, .sheenRoughness = 1.0F, .sheenRoughnessMap = kMap}, .plain = {.sheenColor = kWhite, .sheenRoughness = kAlpha}},
        {.name = "The iridescence in red", .mapped = {.roughness = 0.4F, .iridescence = 1.0F, .iridescenceMap = kMap}, .plain = {.roughness = 0.4F, .iridescence = kRed}},
        {.name = "The thickness of the film in green", .mapped = {.roughness = 0.4F, .iridescence = 1.0F, .iridescenceThicknessMinimum = 200.0F, .iridescenceThicknessMaximum = 700.0F, .iridescenceThicknessMap = kMap}, .plain = {.roughness = 0.4F, .iridescence = 1.0F, .iridescenceThicknessMaximum = 400.0F}},
        {.name = "The anisotropy in blue along red and green", .mapped = {.metallic = 1.0F, .roughness = 0.4F, .anisotropy = 1.0F, .anisotropyMap = kMap}, .plain = {.metallic = 1.0F, .roughness = 0.4F, .anisotropy = kBlue, .anisotropyRotation = std::atan2(2.0F * kGreen - 1.0F, 2.0F * kRed - 1.0F)}},
        {.name = "The diffuse transmission in alpha", .mapped = {.diffuseTransmission = 1.0F, .diffuseTransmissionMap = kMap}, .plain = {.diffuseTransmission = kAlpha}},
        {.name = "The color of the diffuse transmission", .mapped = {.diffuseTransmission = 1.0F, .diffuseTransmissionColorMap = kMap}, .plain = {.diffuseTransmission = 1.0F, .diffuseTransmissionColor = kColor}},
        {.name = "The retroreflection in red", .mapped = {.roughness = 0.4F, .retroreflection = 1.0F, .retroreflectionMap = kMap}, .plain = {.roughness = 0.4F, .retroreflection = kRed}},
    }};
    // clang-format on

    expectChannels(channels);
}

// The maps of the transmission, its scatter and the thickness of its volume give the layers their channels too, on the devices that draw what lies behind a surface through it.
TEST_P(GpuMaterial3DTest, ReadsTheMapsOfATransmissionFromTheirChannels) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    if (!samplesViewDepth()) {
        GTEST_SKIP() << "This device samples no depth image of 3D views, which transmissive surfaces read.";
    }

    using Material3D = graphics3d::Material3D;
    constexpr Material3D::Map kMap{.layer = 0};
    constexpr math::Color kColor{kRed, kGreen, kBlue, 1.0F};
    constexpr math::Color kTint{1.0F, 0.8F, 0.5F, 1.0F};
    // clang-format off
    const std::array<Channel, 4> channels{{
        {.name = "The transmission in red", .mapped = {.baseColor = kTint, .roughness = 0.0F, .transmission = 1.0F, .transmissionMap = kMap}, .plain = {.baseColor = kTint, .roughness = 0.0F, .transmission = kRed}},
        {.name = "The thickness of the volume in green", .mapped = {.roughness = 0.0F, .transmission = 1.0F, .refraction = Material3D::Refraction::Planar, .thickness = 1.0F, .attenuationColor = kTint, .attenuationDistance = 0.5F, .thicknessMap = kMap}, .plain = {.roughness = 0.0F, .transmission = 1.0F, .refraction = Material3D::Refraction::Planar, .thickness = kGreen, .attenuationColor = kTint, .attenuationDistance = 0.5F}},
        {.name = "The scatter of the transmission in alpha", .mapped = {.roughness = 0.0F, .transmission = 1.0F, .transmissionScatter = 1.0F, .transmissionScatterMap = kMap}, .plain = {.roughness = 0.0F, .transmission = 1.0F, .transmissionScatter = kAlpha}},
        {.name = "The color of the scatter", .mapped = {.roughness = 0.0F, .transmission = 1.0F, .transmissionScatter = 1.0F, .transmissionScatterColorMap = kMap}, .plain = {.roughness = 0.0F, .transmission = 1.0F, .transmissionScatter = 1.0F, .transmissionScatterColor = kColor}},
    }};
    // clang-format on

    expectChannels(channels);
}

// A thin wall that scatters the light it lets through sends the share (1 + g) / 2 of it on to its other side and the rest back in the color of the scatter, and keeps the light that never entered in its own color.
TEST_P(GpuMaterial3DTest, SplitsTheScatterOfAThinWallBetweenItsSides) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    if (!samplesViewDepth()) {
        GTEST_SKIP() << "This device samples no depth image of 3D views, which transmissive surfaces read.";
    }

    constexpr float kTransmission = 0.8F;
    constexpr float kScatter = 0.5F;
    constexpr float kEntered = kTransmission * kScatter;
    constexpr math::Color kColor{0.3F, 1.0F, 0.6F, 1.0F};
    const math::Vec3 color = getLinear(kColor);
    for (const float anisotropy : {-0.5F, 0.0F, 0.6F}) {
        const graphics3d::Material3D::Options paper{.roughness = 1.0F, .transmission = kTransmission, .specular = 0.0F, .transmissionScatter = kScatter, .transmissionScatterColor = kColor, .transmissionScatterAnisotropy = anisotropy};
        // clang-format off
        expectUnderSun("The paper with the sun behind", paper, {0.3F, 0.2F, -1.0F}, [color, anisotropy](const Reflection& reflection) {
            return color * (kEntered * (1.0F + anisotropy) * 0.5F * -reflection.normalLight);
        });
        expectUnderSun("The paper with the sun in front", paper, {0.3F, 0.2F, 1.0F}, [color, anisotropy](const Reflection& reflection) {
            return (color * (kEntered * (1.0F - anisotropy) * 0.5F) + makeGray(1.0F - kTransmission)) * reflection.normalLight;
        });
        // clang-format on
    }
}

// A slab of glass across the view shifts the edge of a white wall behind it by the law of Snell, and its dispersion shifts it less in red and more in blue, by 1 part in 40 of what the index of refraction exceeds 1 for each unit of the dispersion.
TEST_P(GpuMaterial3DTest, SplitsTheColorsBehindADispersiveSlab) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    if (!samplesViewDepth()) {
        GTEST_SKIP() << "This device samples no depth image of 3D views, which transmissive surfaces read.";
    }

    constexpr float kTurn = math::Math::kPi / 4.0F;
    constexpr float kIor = 1.5F;
    constexpr float kDispersion = 10.0F;
    constexpr float kThickness = 1.0F;

    // The view spans a meter at the slab from far away, so its rays run side by side and a pixel spans 1 part in 64 of a meter there, and a little more at the wall behind it.
    constexpr float kDistance = 200.0F;
    constexpr float kWall = 3.0F;
    camera.position = {0.0F, 0.0F, kDistance};
    camera.nearPlane = kDistance - 10.0F;
    camera.farPlane = kDistance + 10.0F;
    camera.fieldOfView = 2.0F * std::atan(0.5F / kDistance);

    coverView({.roughness = 0.0F, .transmission = 1.0F, .ior = kIor, .refraction = graphics3d::Material3D::Refraction::Planar, .thickness = kThickness, .dispersion = kDispersion}, kTurn, 4.0F);
    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit});
    static_cast<void>(world->add({.mesh = makeQuad(8.0F), .materials = {white}, .transform = placedAt({4.0F, 0.0F, -kWall})}));
    const graphics::Device::TargetLight light = readLight(3);

    // The normal of the slab leans to the right, so the glass turns the rays to the left and the edge at the middle of the view shows to the right of it. The white columns of a channel run from that edge to the right side of the view.
    std::array<float, 3> whiteColumns{};
    const math::Vec3 full = getLight(light, kSize - 1, kSize / 2);
    ASSERT_GT(full.x, 0.8F);
    ASSERT_GT(full.y, 0.8F);
    ASSERT_GT(full.z, 0.8F);
    for (int x = 0; x < kSize; ++x) {
        const math::Vec3 pixel = getLight(light, x, kSize / 2);
        whiteColumns[0] += pixel.x / full.x;
        whiteColumns[1] += pixel.y / full.y;
        whiteColumns[2] += pixel.z / full.z;
    }

    constexpr float kSpread = (kIor - 1.0F) * 0.025F * kDispersion;
    const std::array<float, 3> iors{kIor - kSpread, kIor, kIor + kSpread};
    for (std::size_t channel = 0; channel < iors.size(); ++channel) {
        const float expected = kSize * (0.5F - getSlabShift(kThickness, kTurn, iors.at(channel)) * kDistance / (kDistance + kWall));
        EXPECT_NEAR(whiteColumns.at(channel), expected, 0.75F) << "Channel " << channel << " bends by an index of refraction of " << iors.at(channel) << ".";
    }
}

// A mirror shows the edge between two faces of the sky sharp, and the edge blurs more with every step of the roughness.
TEST_P(GpuMaterial3DTest, BlursTheReflectionOfTheSkyMoreWithEveryStepOfTheRoughness) {
    const Device::FormatSupport& halves = fixture->engine().getGraphics().getGpu().getCapabilities().getFormat(Device::PixelFormat::Rgba16Float);
    if (!halves.mipmaps) {
        GTEST_SKIP() << "The device makes no mip levels of half floats, so it bakes no environments.";
    }

    // The turn sends the ray of the middle of the view to the edge between the faces of +X and +Z of the sky.
    constexpr float kTurn = math::Math::kPi / 8.0F;
    const math::Vec3 right = getLinear(math::Color::fromHex(lighting3d::Environment3D::kDebugColors[0]));
    const math::Vec3 front = getLinear(math::Color::fromHex(lighting3d::Environment3D::kDebugColors[4]));
    const lighting3d::Environment3D sky = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Debug, .resolution = 128});
    const float whole = std::abs((right - front).x);
    float before = std::numeric_limits<float>::max();
    for (const float roughness : {0.0F, 0.2F, 0.4F, 0.6F, 0.8F, 1.0F}) {
        coverView({.metallic = 1.0F, .roughness = roughness}, kTurn);
        world->setEnvironment(sky);
        const graphics::Device::TargetLight light = readLight(3);
        const float step = std::abs((getLight(light, kSize / 2 + 5, kSize / 2) - getLight(light, kSize / 2 - 6, kSize / 2)).x);
        EXPECT_LT(step, before - whole * 0.02F) << "A roughness of " << roughness << " blurs no more than the one before it.";
        before = step;
        if (roughness > 0.0F) {
            continue;
        }

        EXPECT_NEAR(step, whole, whole * 0.05F);
        for (const int x : {8, kSize - 9}) {
            const math::Vec3 ray = getRay(x, kSize / 2);
            const math::Vec3 normal = getNormal(kTurn);
            const math::Vec3 reflected = ray - normal * (2.0F * math::Vec3::dot(ray, normal));
            expectLight(getLight(light, x, kSize / 2), reflected.x > reflected.z ? right : front, 0.02F, x, kSize / 2, "The mirror");
        }
    }
}

// The light that crosses a volume takes the attenuation color once for each attenuation distance of its way through it, so a slab twice as thick takes it twice.
TEST_P(GpuMaterial3DTest, TintsTheLightThatCrossesAVolumeByItsLength) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    if (!samplesViewDepth()) {
        GTEST_SKIP() << "This device samples no depth image of 3D views, which transmissive surfaces read.";
    }

    constexpr float kDistance = 0.5F;
    constexpr math::Color kTint{1.0F, 0.8F, 0.5F, 1.0F};
    const math::Vec3 tint = getLinear(kTint);
    // clang-format off
    const auto readMiddle = [this](const graphics3d::Material3D::Options& options) {
        coverView(options);
        const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit});
        static_cast<void>(world->add({.mesh = makeQuad(20.0F), .materials = {white}, .transform = placedAt({0.0F, 0.0F, -3.0F})}));
        return getLight(readLight(3), kSize / 2, kSize / 2);
    };
    // clang-format on

    for (const float thickness : {0.5F, 1.0F}) {
        graphics3d::Material3D::Options options{.roughness = 0.0F, .transmission = 1.0F, .refraction = graphics3d::Material3D::Refraction::Planar, .thickness = thickness};
        const math::Vec3 clear = readMiddle(options);
        options.attenuationColor = kTint;
        options.attenuationDistance = kDistance;
        const math::Vec3 tinted = readMiddle(options);

        const float lengths = thickness / kDistance;
        const math::Vec3 expected{clear.x * std::pow(tint.x, lengths), clear.y * std::pow(tint.y, lengths), clear.z * std::pow(tint.z, lengths)};
        ASSERT_GT(clear.x, 0.8F);
        expectLight(tinted, expected, 0.01F, kSize / 2, kSize / 2, "The light through the volume");
    }
}

// The flakes of a paint stand apart near the eye, each a round fleck whose radius spans 0.3 of its cell in the share of the cells that the flakes take, with the paint between them as it is.
TEST_P(GpuMaterial3DTest, ScattersFlakesOverTheirShareOfASurface) {
    constexpr math::Color kColor{1.0F, 0.8F, 0.5F, 1.0F};
    constexpr float kFleck = math::Math::kPi * 0.3F * 0.3F;
    constexpr float kCount = static_cast<float>(kSize * kSize);
    const math::Vec3 color = getLinear(kColor);
    for (const float share : {0.5F, 1.0F}) {
        graphics3d::Material3D::Options paint = makeBlack();
        paint.flakes = share;
        paint.flakeDensity = 40.0F;
        paint.flakeTilt = 0.0F;
        paint.flakeRoughness = 0.2F;
        paint.flakeColor = kColor;
        coverView(paint);
        addSky();

        const graphics::Device::TargetLight light = readLight(3);
        float covered = 0.0F;
        int bare = 0;
        int whole = 0;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                const math::Vec3 pixel = getLight(light, x, y);
                const float part = pixel.x / color.x;
                ASSERT_LE(part, 1.03F);
                covered += part;
                bare += part < 0.01F ? 1 : 0;

                // A metal reflects an even sky of a radiance of 1 in its own color. The edge of a fleck fades over a pixel, so a part under 0.98 belongs to a pixel that the fleck does not fill.
                if (part > 0.98F) {
                    expectLight(pixel, color, 0.01F, x, y, "A fleck");
                    ++whole;
                }
            }
        }

        EXPECT_NEAR(covered / kCount, share * kFleck, 0.05F) << "A share of " << share << " of the cells holds a fleck.";
        EXPECT_GT(static_cast<float>(bare), (1.0F - share * kFleck) * kCount * 0.7F);
        EXPECT_GT(static_cast<float>(whole), share * kFleck * kCount * 0.3F);
    }
}

// Far from the eye, where many cells share a pixel, the flakes blend into the paint as a metal of their share, with a roughness that their tilts widen.
TEST_P(GpuMaterial3DTest, BlendsFlakesSmallerThanAPixelIntoTheirAverage) {
    constexpr math::Color kColor{1.0F, 0.8F, 0.5F, 1.0F};
    constexpr float kFlakes = 0.8F;
    constexpr float kTilt = 0.3F;
    constexpr float kFlakeRoughness = 0.2F;
    graphics3d::Material3D::Options paint = makeBlack();
    paint.roughness = 0.4F;
    paint.flakes = kFlakes;
    paint.flakeDensity = 2000.0F;
    paint.flakeTilt = kTilt;
    paint.flakeRoughness = kFlakeRoughness;
    paint.flakeColor = kColor;
    // clang-format off
    expectUnderSun("The paint", paint, {0.3F, 0.2F, 1.0F}, [color = getLinear(kColor)](const Reflection& reflection) {
        const float share = kFlakes * 0.28F;
        const float roughness = 0.4F + (std::sqrt(kFlakeRoughness * kFlakeRoughness + kTilt) - 0.4F) * share;

        // The black paint leaves the base the color of the flakes by their share, which the metal of that share reflects and the rest scatters under the share that the metal reflects at a view this close to head-on.
        const math::Vec3 base = color * share;
        const math::Vec3 fresnel{getFresnel(base.x * share, share, reflection.viewHalf), getFresnel(base.y * share, share, reflection.viewHalf), getFresnel(base.z * share, share, reflection.viewHalf)};
        const float scattered = (1.0F - share) * reflection.normalLight;
        const math::Vec3 diffuse{(1.0F - base.x * share) * base.x * scattered, (1.0F - base.y * share) * base.y * scattered, (1.0F - base.z * share) * base.z * scattered};
        return diffuse + fresnel * getHighlight(reflection, roughness);
    });
    // clang-format on
}

// A texture projected on the planes of the world blends its planes by how squarely the surface faces them, as sharply as the projection asks, whatever the texture coordinates of the mesh.
TEST_P(GpuMaterial3DTest, BlendsAProjectedTextureByTheFacingOfItsPlanes) {
    constexpr float kTurn = math::Math::kPi / 6.0F;
    constexpr float kScale = 0.4F;
    for (const float sharpness : {1.0F, 4.0F}) {
        coverView({.baseColorTexture = makeSplit(), .roughness = 1.0F, .projection = graphics3d::Material3D::Projection::World, .projectionScale = kScale, .projectionSharpness = sharpness, .specular = 0.0F}, kTurn);
        addSky();

        const graphics::Device::TargetLight light = readLight(3);
        const float side = std::pow(std::sin(kTurn), sharpness);
        const float front = std::pow(std::cos(kTurn), sharpness);
        int compared = 0;
        for (int x = 0; x < kSize; ++x) {
            const math::Vec3 point = findPoint(x, kSize / 2, kTurn) * kScale;
            if (!isClearOfSplit(point.x) || !isClearOfSplit(point.z)) {
                continue;
            }

            // The plane that faces the x axis runs against z, and the one that faces the z axis along x.
            const math::Vec3 expected = (readSplit(-point.z) * side + readSplit(point.x) * front) * (1.0F / (side + front));
            expectLight(getLight(light, x, kSize / 2), expected, 0.01F, x, kSize / 2, "The projected texture");
            ++compared;
        }
        EXPECT_GT(compared, kSize / 2);
    }
}

// An image that a projection lays on a box stands upright and never mirrored on its four walls, lies with its top toward negative z on its top face, and shows whole from below on its bottom face, along the world and along the box, lit by its normals and unlit by its faces alone.
TEST_P(GpuMaterial3DTest, StandsAProjectedImageUprightOnEverySide) {
    constexpr std::array<math::Color, 4> kQuarters{{{1.0F, 0.0F, 0.0F, 1.0F}, {0.0F, 1.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F, 1.0F}, {1.0F, 1.0F, 0.0F, 1.0F}}};
    struct Side {
        std::string_view name;
        math::Vec3 facing;
        math::Vec3 up;
    };

    const std::array<Side, 6> sides{{
        {"front", {0.0F, 0.0F, 1.0F}, math::Vec3::up()},
        {"right", {1.0F, 0.0F, 0.0F}, math::Vec3::up()},
        {"back", {0.0F, 0.0F, -1.0F}, math::Vec3::up()},
        {"left", {-1.0F, 0.0F, 0.0F}, math::Vec3::up()},
        {"top", {0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, -1.0F}},
        {"bottom", {0.0F, -1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}},
    }};
    using Material = graphics3d::Material3D;
    using Look = std::pair<Material::Projection, Material::Model>;
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    for (const auto& [projection, model] : {Look{Material::Projection::World, Material::Model::Unlit}, Look{Material::Projection::Object, Material::Model::Unlit}, Look{Material::Projection::World, Material::Model::Lit}, Look{Material::Projection::Object, Material::Model::Lit}}) {
        // The image spans the 2 meters of a side, from its middle outward.
        const Material material = Material::create({.model = model, .baseColorTexture = makeTexels(2, 2, kQuarters), .roughness = 1.0F, .baseColorTransform = {.offset = {0.5F, 0.5F}}, .projection = projection, .projectionScale = 0.5F, .specular = 0.0F});
        world = std::make_shared<graphics3d::RenderWorld3D>();
        addSky();
        static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::box({.size = {2.0F, 2.0F, 2.0F}})), .materials = {material}}));
        for (const Side& side : sides) {
            camera.position = side.facing * 4.0F;
            camera.rotation = math::Quat::lookRotation(side.facing * -1.0F, side.up);
            const math::Vec3 right = math::Vec3::cross(side.up, side.facing);
            const graphics::Device::TargetLight light = readLight(3);
            for (std::size_t quarter = 0; quarter < kQuarters.size(); ++quarter) {
                const math::Vec3 across = right * (quarter % 2 == 0 ? -0.5F : 0.5F);
                const math::Vec3 above = side.up * (quarter < 2 ? 0.5F : -0.5F);
                const math::Vec3 pixel = camera.project(side.facing + across + above, destination);
                expectLight(getLight(light, static_cast<int>(pixel.x), static_cast<int>(pixel.y)), getLinear(kQuarters.at(quarter)), 0.01F, static_cast<int>(pixel.x), static_cast<int>(pixel.y), side.name);
            }
        }
    }
}

// Both sides of a sheet show one projected image, which its back shows from behind, so a hole of the image goes through.
TEST_P(GpuMaterial3DTest, ShowsAProjectedImageFromBehindOnTheBackOfASheet) {
    using Projection = graphics3d::Material3D::Projection;
    constexpr std::array<math::Color, 2> kHalves{{{1.0F, 0.0F, 0.0F, 1.0F}, {0.0F, 1.0F, 0.0F, 1.0F}}};
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    for (const Projection projection : {Projection::World, Projection::Object}) {
        coverView({.model = graphics3d::Material3D::Model::Unlit, .baseColorTexture = makeTexels(2, 1, kHalves), .baseColorTransform = {.offset = {0.5F, 0.0F}}, .projection = projection, .projectionScale = 0.5F, .doubleSided = true});
        for (const float side : {1.0F, -1.0F}) {
            camera.position = {0.0F, 0.0F, side * 4.0F};
            camera.rotation = math::Quat::lookRotation({0.0F, 0.0F, -side}, math::Vec3::up());
            const graphics::Device::TargetLight light = readLight(3);
            for (std::size_t half = 0; half < kHalves.size(); ++half) {
                const math::Vec3 pixel = camera.project({half == 0 ? -0.5F : 0.5F, 0.0F, 0.0F}, destination);
                expectLight(getLight(light, static_cast<int>(pixel.x), static_cast<int>(pixel.y)), getLinear(kHalves.at(half)), 0.01F, static_cast<int>(pixel.x), static_cast<int>(pixel.y), side > 0.0F ? "The front" : "The back");
            }
        }
    }
}

// A normal texture on the planes of a projection leans along its own coordinates, which its transform turned, so half a turn leans it to the other side.
TEST_P(GpuMaterial3DTest, TurnsTheNormalsOfAProjectedTextureWithItsTransform) {
    constexpr std::array<std::uint8_t, 4> kLean{191, 128, 238, 255};
    const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(std::span(kLean))};
    const graphics::Texture lean = fixture->engine().getGraphics().createTexture({.width = 1, .height = 1, .levels = levels}, {.colorSpace = graphics::Texture::ColorSpace::Linear});
    for (const float turn : {0.0F, math::Math::kPi}) {
        const float side = turn > 0.0F ? -1.0F : 1.0F;
        for (const float from : {1.0F, -1.0F}) {
            coverView({.roughness = 1.0F, .normalTexture = lean, .normalTransform = {.rotation = turn}, .projection = graphics3d::Material3D::Projection::World, .specular = 0.0F});
            addSun({from * std::sin(math::Math::kPi / 3.0F), 0.0F, 0.5F});
            const graphics::Device::TargetLight light = readLight(3);

            // The normal leans by 30 degrees, so the sun at 60 degrees meets it at 30 on the side that it leans to and at a right angle on the other one.
            expectLight(getLight(light, kSize / 2, kSize / 2), makeGray(from == side ? std::cos(math::Math::kPi / 6.0F) : 0.0F), 0.02F, kSize / 2, kSize / 2, "The leaning wall");
        }
    }
}

// A projection in the space of the mesh moves with it, while one in the space of the world stays as the mesh moves through it.
TEST_P(GpuMaterial3DTest, MovesAProjectedTextureWithItsMeshOnlyInItsOwnSpace) {
    using Projection = graphics3d::Material3D::Projection;
    constexpr float kScale = 0.4F;
    constexpr float kOffset = 0.8F;
    for (const Projection projection : {Projection::World, Projection::Object}) {
        coverView({.baseColorTexture = makeSplit(), .roughness = 1.0F, .projection = projection, .projectionScale = kScale, .specular = 0.0F}, 0.0F, 20.0F, {kOffset, 0.0F, 0.0F});
        addSky();

        const bool moves = projection == Projection::Object;
        const graphics::Device::TargetLight light = readLight(3);
        int compared = 0;
        for (int x = 0; x < kSize; ++x) {
            const float place = (findPoint(x, kSize / 2, 0.0F).x - (moves ? kOffset : 0.0F)) * kScale;
            if (!isClearOfSplit(place)) {
                continue;
            }

            expectLight(getLight(light, x, kSize / 2), readSplit(place), 0.01F, x, kSize / 2, moves ? "The texture of the mesh" : "The texture of the world");
            ++compared;
        }
        EXPECT_GT(compared, kSize / 2);
    }
}

// A texture along the world stays where it is as the origin of the world moves, plain and with the random shifts of stochastic tiling, also where the origin crosses the kilometer after which the pattern starts again.
TEST_P(GpuMaterial3DTest, KeepsATextureOfTheWorldInItsPlaceAsTheOriginMoves) {
    constexpr float kScale = 0.7F;
    constexpr float kDifference = 0.05F;
    for (const bool stochastic : {false, true}) {
        coverView({.baseColorTexture = makeSplit(), .roughness = 1.0F, .projection = graphics3d::Material3D::Projection::World, .projectionScale = kScale, .stochasticTiling = stochastic, .specular = 0.0F}, math::Math::kPi / 6.0F);
        addSky();
        const graphics::Device::TargetLight before = readLight(3);

        for (const math::DVec3& offset : {math::DVec3{413.3, 27.9, -360.1}, math::DVec3{1204.6, -31.7, 777.7}}) {
            world->setOrigin(world->getOrigin() + offset);
            camera.shiftOrigin(offset);
            const graphics::Device::TargetLight after = readLight(3);

            // The positions round at other places around the new origin, which may turn the pixels on an edge between two texels, while a texture that moved turns a large share of the view.
            int turned = 0;
            for (int y = 0; y < kSize; ++y) {
                for (int x = 0; x < kSize; ++x) {
                    turned += (getLight(after, x, y) - getLight(before, x, y)).getLength() > kDifference ? 1 : 0;
                }
            }
            EXPECT_LT(turned, kSize * kSize / 25) << (stochastic ? "Stochastic tiling" : "Plain tiling") << " around " << world->getOrigin().x << " meters.";
        }

        camera.shiftOrigin(world->getOrigin() * -1.0);
    }
}

// Stochastic tiling reads a repeated texture at three places that the corners of its grid shift at random and blends them toward the nearest corner and the brighter read, so the repeats that plain tiling shows are gone.
TEST_P(GpuMaterial3DTest, TilesATextureAtRandomWithoutItsRepeats) {
    constexpr int kTexels = 4;
    constexpr float kSide = 20.0F;
    constexpr float kRepeats = 12.0F;
    std::array<math::Color, 16> texels{};
    for (std::size_t index = 0; index < texels.size(); ++index) {
        const std::size_t color = index * 5 % 8;
        texels.at(index) = {(color & 1U) != 0 ? 1.0F : 0.0F, (color & 2U) != 0 ? 1.0F : 0.0F, (color & 4U) != 0 ? 1.0F : 0.0F, 1.0F};
    }

    coverView({.baseColorTexture = makeTexels(kTexels, kTexels, texels), .roughness = 1.0F, .baseColorTransform = {.scale = {kRepeats, kRepeats}}, .stochasticTiling = true, .specular = 0.0F}, 0.0F, kSide);
    addSky();
    const graphics::Device::TargetLight light = readLight(3);

    // clang-format off
    const auto readTexel = [&texels](math::Vec2 place) {
        const int column = std::min(static_cast<int>(getFraction(place.x) * kTexels), kTexels - 1);
        const int row = std::min(static_cast<int>(getFraction(place.y) * kTexels), kTexels - 1);
        return getLinear(texels.at(static_cast<std::size_t>(row * kTexels + column)));
    };
    const auto isClearOfEdges = [](const Tile& tile) {
        const float across = getFraction(tile.place.x * kTexels);
        const float down = getFraction(tile.place.y * kTexels);
        return std::min(across, down) > 0.02F && std::max(across, down) < 0.98F;
    };
    // clang-format on

    int compared = 0;
    int moved = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const math::Vec3 point = findPoint(x, y, 0.0F);
            const math::Vec2 coordinates = math::Vec2{point.x / kSide + 0.5F, 0.5F - point.y / kSide} * kRepeats;
            const std::array<Tile, 3> tiles = findTiles(coordinates);
            if (!std::ranges::all_of(tiles, isClearOfEdges)) {
                continue;
            }

            math::Vec3 blend{};
            float total = 0.0F;
            for (const Tile& tile : tiles) {
                const math::Vec3 read = readTexel(tile.place);
                const float brightness = read.x * 0.2126F + read.y * 0.7152F + read.z * 0.0722F;
                const float weight = (0.4F + 0.6F * brightness) * std::pow(tile.share, 7.0F);
                blend = blend + read * weight;
                total += weight;
            }

            const math::Vec3 pixel = getLight(light, x, y);
            expectLight(pixel, blend * (1.0F / total), 0.02F, x, y, "The random tiling");
            moved += (pixel - readTexel(coordinates)).getLength() > 0.5F ? 1 : 0;
            ++compared;
        }
    }

    EXPECT_GT(compared, kSize * kSize / 2);
    EXPECT_GT(moved, compared / 3) << "Most reads land on other texels than the ones that plain tiling repeats.";
}

// A texture transform scales the texture coordinates, then turns them and then shifts them, as the texture transform of glTF does.
TEST_P(GpuMaterial3DTest, ScalesTurnsAndShiftsTheCoordinatesOfATexture) {
    constexpr float kSide = 4.0F;
    constexpr float kTurn = math::Math::kPi / 5.0F;
    constexpr math::Vec2 kScale{2.0F, 1.5F};
    constexpr math::Vec2 kOffset{0.3F, 0.1F};
    coverView({.baseColorTexture = makeSplit(), .roughness = 1.0F, .baseColorTransform = {.offset = kOffset, .rotation = kTurn, .scale = kScale}, .specular = 0.0F}, 0.0F, kSide);
    addSky();

    const graphics::Device::TargetLight light = readLight(3);
    int compared = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const math::Vec3 point = findPoint(x, y, 0.0F);
            const math::Vec2 scaled{(point.x / kSide + 0.5F) * kScale.x, (0.5F - point.y / kSide) * kScale.y};
            const float place = std::cos(kTurn) * scaled.x + std::sin(kTurn) * scaled.y + kOffset.x;
            if (std::max(std::abs(point.x), std::abs(point.y)) > kSide * 0.49F || !isClearOfSplit(place)) {
                continue;
            }

            expectLight(getLight(light, x, y), readSplit(place), 0.01F, x, y, "The turned texture");
            ++compared;
        }
    }
    EXPECT_GT(compared, kSize * kSize / 2);
}

// A light map lights a surface along the second texture coordinates of its mesh with its color times the fourth power of its alpha times its range, in place of the light of the sky.
TEST_P(GpuMaterial3DTest, LightsASurfaceByItsLightMapInPlaceOfTheSky) {
    constexpr float kRange = 2.0F * math::Math::kPi;
    constexpr std::array<std::array<std::uint8_t, 4>, 2> kTexels{{{255, 102, 0, 204}, {0, 51, 255, 153}}};
    const graphics3d::Material3D material = graphics3d::Material3D::create({.roughness = 1.0F, .specular = 0.0F, .lightMapRange = kRange, .mapTexture = makeMap(kTexels), .lightMap = {.layer = 0, .transform = {.texCoord = 1}}});
    static_cast<void>(world->add({.mesh = makeLitWall(), .materials = {material}}));
    addSky();

    const graphics::Device::TargetLight light = readLight(3);
    for (const std::array<int, 2>& pixel : kPixels) {
        const std::array<std::uint8_t, 4>& texel = kTexels.at(findPoint(pixel[0], pixel[1], 0.0F).y > 0.0F ? 1 : 0);
        const float scale = std::pow(static_cast<float>(texel[3]) / 255.0F, 4.0F) * kRange / math::Math::kPi / 255.0F;
        const math::Vec3 expected = math::Vec3{static_cast<float>(texel[0]), static_cast<float>(texel[1]), static_cast<float>(texel[2])} * scale;
        expectLight(getLight(light, pixel[0], pixel[1]), expected, 0.005F, pixel[0], pixel[1], "The light map");
    }
}

// A mirrored map shows the texels beside its edge on both sides of the edge, and none of those at its other end, which the sampler that repeats lies next to them.
TEST_P(GpuMaterial3DTest, KeepsTheOtherEndOfAMirroredMapOutOfItsEdge) {
    constexpr std::array<std::array<std::uint8_t, 4>, 4> kTexels{{{255, 0, 0, 255}, {255, 0, 0, 255}, {255, 0, 0, 255}, {0, 255, 0, 255}}};
    const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(std::span(kTexels))};
    graphics::Texture::Options options{.filter = graphics::Texture::Filter::Linear, .colorSpace = graphics::Texture::ColorSpace::Linear};
    options.setWrap(graphics::Texture::Wrap::Repeat);
    const graphics::Texture map = fixture->engine().getGraphics().createTexture({.type = Device::TextureType::Array, .width = 4, .height = 1, .layers = 1, .levels = levels}, options);
    const graphics3d::Material3D material = graphics3d::Material3D::create({.roughness = 1.0F, .specular = 0.0F, .lightMapRange = math::Math::kPi, .mapTexture = map, .lightMap = {.layer = 0, .transform = {.texCoord = 1, .offset = {-0.5F, 0.0F}}, .wrapU = graphics::Texture::Wrap::Mirror}});
    static_cast<void>(world->add({.mesh = makeLitWall(), .materials = {material}}));

    // The edge lies in the middle of the wall, whose second coordinates run up it over 5 meters, so a texel spans 1.25 meters.
    const graphics::Device::TargetLight light = readLight(3);
    int compared = 0;
    for (int y = 0; y < kSize; ++y) {
        if (std::abs(findPoint(kSize / 2, y, 0.0F).y) < 1.0F) {
            expectLight(getLight(light, kSize / 2, y), {1.0F, 0.0F, 0.0F}, 0.005F, kSize / 2, y, "The mirrored map");
            ++compared;
        }
    }
    EXPECT_GT(compared, 4);
}

// A normal texture that leans to the right takes more of a baked light from the right than the mesh does and less of one from the left, by the direction map, which lies along coordinates of its own.
TEST_P(GpuMaterial3DTest, TurnsTheLightOfALightMapByTheNormalsOfTheMaterial) {
    // The light map holds its range everywhere. The light of the lower half comes from the right, against the way that the second coordinate runs down the image, and that of the upper half from the left, both 0.6 along the wall and 0.8 from it.
    constexpr std::array<std::array<std::uint8_t, 4>, 4> kTexels{{{255, 255, 255, 255}, {255, 255, 255, 255}, {128, 51, 230, 255}, {128, 204, 230, 255}}};
    constexpr std::array<std::uint8_t, 4> kLean{204, 128, 230, 255};
    const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(std::span(kLean))};
    const graphics::Texture lean = fixture->engine().getGraphics().createTexture({.width = 1, .height = 1, .levels = levels}, {.colorSpace = graphics::Texture::ColorSpace::Linear});
    const graphics3d::Material3D material = graphics3d::Material3D::create({.roughness = 1.0F, .normalTexture = lean, .specular = 0.0F, .lightMapRange = math::Math::kPi, .mapTexture = makeMap(kTexels, 2), .lightMap = {.layer = 0, .transform = {.texCoord = 1}}, .lightMapDirection = {.layer = 1, .transform = {.texCoord = 1}}});
    static_cast<void>(world->add({.mesh = makeLitWall(), .materials = {material}}));

    // Light from one direction lights a surface by the cube of the middle of 1 and the cosine to it, against that of the mesh.
    const graphics::Device::TargetLight light = readLight(3);
    for (const std::array<int, 2>& pixel : kPixels) {
        const float cosine = findPoint(pixel[0], pixel[1], 0.0F).y < 0.0F ? 1.0F : 0.28F;
        const float share = (0.5F + 0.5F * cosine) / 0.9F;
        expectLight(getLight(light, pixel[0], pixel[1]), makeGray(share * share * share), 0.02F, pixel[0], pixel[1], "The turned light map");
    }
}

// A light keeps the share of the channel of the shadow mask that it names, on the surfaces that receive shadows, and every other light shines past the mask.
TEST_P(GpuMaterial3DTest, HoldsBackAMixedLightByItsChannelOfTheShadowMask) {
    using ShadowMask = lighting3d::Light3D::ShadowMask;
    constexpr std::array<std::array<std::uint8_t, 4>, 4> kTexels{{{0, 0, 0, 255}, {0, 0, 0, 255}, {255, 51, 255, 255}, {255, 204, 255, 255}}};
    const graphics3d::Material3D material = graphics3d::Material3D::create({.roughness = 1.0F, .specular = 0.0F, .mapTexture = makeMap(kTexels, 2), .lightMap = {.layer = 0, .transform = {.texCoord = 1}}, .shadowMask = {.layer = 1, .transform = {.texCoord = 1}}});
    const graphics3d::MeshInstance3D wall = world->add({.mesh = makeLitWall(), .materials = {material}});
    const graphics3d::LightInstance3D sun = world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, 0.0F, -1.0F}, .shadowMask = ShadowMask::Green});
    const graphics3d::LightInstance3D lamp = world->addLight({.type = lighting3d::Light3D::Type::Point, .intensity = 1600.0F * math::Math::kPi, .position = {0.0F, 0.0F, 40.0F}, .range = 1e6F, .shadowMask = ShadowMask::Green});
    for (const bool receives : {true, false}) {
        world->setReceivesShadows(wall, receives);
        for (const graphics3d::LightInstance3D& shown : {sun, lamp}) {
            for (const graphics3d::LightInstance3D& each : {sun, lamp}) {
                lighting3d::Light3D value = world->getLight(each);
                value.visible = each == shown;
                world->setLight(each, value);
            }

            const graphics::Device::TargetLight light = readLight(3);
            for (const std::array<int, 2>& pixel : kPixels) {
                const float share = findPoint(pixel[0], pixel[1], 0.0F).y > 0.0F ? 0.8F : 0.2F;
                expectLight(getLight(light, pixel[0], pixel[1]), makeGray(receives ? share : 1.0F), 0.01F, pixel[0], pixel[1], "The masked light");
            }
        }
    }
}

// The copies of a batch share one material and light themselves from their own parts of its light map, which follow the attributes that they share, while a copy without a part takes the light of the sky.
TEST_P(GpuMaterial3DTest, LightsEachCopyByItsPartOfTheLightMap) {
    constexpr float kRange = 2.0F * math::Math::kPi;
    constexpr std::array<std::array<std::uint8_t, 4>, 2> kTexels{{{255, 102, 0, 204}, {0, 51, 255, 153}}};
    const graphics3d::Material3D material = graphics3d::Material3D::create({.roughness = 1.0F, .specular = 0.0F, .lightMapRange = kRange, .mapTexture = makeMap(kTexels), .lightMap = {.layer = 0}});
    const graphics3d::MeshInstance3D walls = world->add({.mesh = makeQuad(1.0F), .materials = {material}, .attributes = {{1.0F, 2.0F, 3.0F, 4.0F}}});
    const math::Mat4 left = placedAt({-1.0F, 0.0F, 0.0F}, math::Quat::identity());
    const math::Mat4 right = placedAt({1.0F, 0.0F, 0.0F}, math::Quat::identity());
    world->setBatch(walls, graphics3d::Copies3D{.transforms = {left, math::Mat4::identity(), right}, .lightMapPlaces = {{0.2F, 0.0F, 0.1F, 1.0F}, {}, {0.7F, 0.0F, 0.1F, 1.0F}}});
    addSky();

    const graphics::Device::TargetLight light = readLight(3);
    std::array<int, 3> compared{};
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const math::Vec3 point = findPoint(x, y, 0.0F);
            const float column = std::round(point.x);
            if (std::abs(column) > 1.0F || std::abs(point.x - column) > 0.4F || std::abs(point.y) > 0.4F) {
                continue;
            }

            math::Vec3 expected = makeGray(1.0F);
            if (column != 0.0F) {
                const std::array<std::uint8_t, 4>& texel = kTexels.at(column < 0.0F ? 0 : 1);
                expected = math::Vec3{static_cast<float>(texel[0]), static_cast<float>(texel[1]), static_cast<float>(texel[2])} * (std::pow(static_cast<float>(texel[3]) / 255.0F, 4.0F) * kRange / math::Math::kPi / 255.0F);
            }

            expectLight(getLight(light, x, y), expected, 0.005F, x, y, "The part of the light map");
            ++compared.at(static_cast<std::size_t>(column + 1.0F));
        }
    }
    EXPECT_GT(std::ranges::min(compared), 4);
}

// A surface fades between two distances from the eye, away as it recedes when the start is the nearer one and away as it comes near when the start is the farther one.
TEST_P(GpuMaterial3DTest, FadesASurfaceBetweenTwoDistances) {
    constexpr float kTurn = math::Math::kPi / 4.0F;
    constexpr std::array<std::array<float, 2>, 2> kFades{{{3.0F, 5.0F}, {5.0F, 3.0F}}};
    for (const std::array<float, 2>& fade : kFades) {
        coverView({.model = graphics3d::Material3D::Model::Unlit, .alphaMode = graphics3d::Material3D::AlphaMode::Blend, .fadeStart = fade[0], .fadeEnd = fade[1]}, kTurn);

        const graphics::Device::TargetLight light = readLight(3);
        for (int x = 0; x < kSize; ++x) {
            const float distance = (findPoint(x, kSize / 2, kTurn) - camera.position).getLength();
            const float share = 1.0F - std::clamp((distance - fade[0]) / (fade[1] - fade[0]), 0.0F, 1.0F);
            expectLight(getLight(light, x, kSize / 2), makeGray(share), 0.01F, x, kSize / 2, "The faded surface");
        }
    }
}

// A height map lowers a turned surface under its texture coordinates, so the texture shows where the ray of the view meets the lower plane, by the depth that the level of the map leaves of the height scale.
TEST_P(GpuMaterial3DTest, LowersATextureUnderAHeightMapByParallax) {
    constexpr float kTurn = math::Math::kPi / 4.0F;
    constexpr float kSide = 4.0F;
    constexpr float kHeight = 0.1F;
    const math::Vec3 along{std::cos(kTurn), 0.0F, -std::sin(kTurn)};
    for (const int level : {0, 128, 255}) {
        coverView({.baseColorTexture = makeSplit(), .roughness = 1.0F, .specular = 0.0F, .heightScale = kHeight, .mapTexture = makeEvenMap(static_cast<std::uint8_t>(level)), .heightMap = {.layer = 0}}, kTurn, kSide);
        addSky();

        const graphics::Device::TargetLight light = readLight(3);
        const float depth = (1.0F - static_cast<float>(level) / 255.0F) * kHeight * kSide;
        int compared = 0;
        for (int x = 0; x < kSize; ++x) {
            const float surfacePlace = math::Vec3::dot(findPoint(x, kSize / 2, kTurn), along) / kSide + 0.5F;
            const float loweredPlace = math::Vec3::dot(findPoint(x, kSize / 2, kTurn, depth), along) / kSide + 0.5F;
            if (surfacePlace < 0.02F || surfacePlace > 0.98F || !isClearOfSplit(loweredPlace)) {
                continue;
            }

            expectLight(getLight(light, x, kSize / 2), readSplit(loweredPlace), 0.01F, x, kSize / 2, "The lowered texture");
            ++compared;
        }
        EXPECT_GT(compared, kSize / 3);
    }
}

// A surface draws only in the pixels whose stencil passes its comparison, with the reference on the left, where another surface that writes neither color nor depth marked the middle of the view with 5 and left 0 around it.
TEST_P(GpuMaterial3DTest, DrawsWhereTheStencilOfAnotherSurfaceLetsIt) {
    using Compare = Device::CompareFunction;
    struct Case {
        Compare compare = Compare::Always;
        std::uint8_t reference = 0;
        bool inside = false;
        bool outside = false;
    };

    constexpr std::array<Case, 9> kCases{{
        {Compare::Never, 5, false, false},
        {Compare::Less, 3, true, false},
        {Compare::Equal, 5, true, false},
        {Compare::Equal, 3, false, false},
        {Compare::LessEqual, 5, true, false},
        {Compare::Greater, 3, false, true},
        {Compare::NotEqual, 5, false, true},
        {Compare::GreaterEqual, 5, true, true},
        {Compare::Always, 3, true, true},
    }};
    const graphics3d::Material3D::Stencil mark{.front = {.pass = Device::StencilOperation::Replace}, .reference = 5};
    const graphics3d::Material3D marker = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .depthWrite = graphics3d::Material3D::DepthWrite::Never, .colorWrite = {.red = false, .green = false, .blue = false, .alpha = false}, .stencil = mark, .renderOrder = -1});
    for (const int samples : {1, 4}) {
        camera.samples = samples;
        for (const Case& entry : kCases) {
            coverView({.model = graphics3d::Material3D::Model::Unlit, .stencil = graphics3d::Material3D::Stencil{.front = {.compare = entry.compare}, .reference = entry.reference}});
            static_cast<void>(world->add({.mesh = makeQuad(2.0F), .materials = {marker}, .transform = placedAt({0.0F, 0.0F, 0.5F})}));

            const graphics::Device::TargetLight light = readLight(3);
            const std::string what = "The comparison \"" + std::string(core::EnumNames<Compare>::name(entry.compare)) + "\" with " + std::to_string(entry.reference) + " and " + std::to_string(samples) + " samples";
            expectLight(getLight(light, kSize / 2, kSize / 2), makeGray(entry.inside ? 1.0F : 0.0F), 0.01F, kSize / 2, kSize / 2, what);
            expectLight(getLight(light, 3, 3), makeGray(entry.outside ? 1.0F : 0.0F), 0.01F, 3, 3, what);
        }
    }
}

// A silhouette shows only where a wall hides the surface: the surface marks the pixels it shows in, and its copy, which draws behind what is nearer, keeps out of them.
TEST_P(GpuMaterial3DTest, ShowsTheSilhouetteOfASurfaceThroughAWall) {
    using Options = graphics3d::Material3D::Options;
    constexpr graphics3d::Material3D::Model kUnlit = graphics3d::Material3D::Model::Unlit;
    const Options walls{.model = kUnlit, .baseColor = {.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F}, .renderOrder = -1};
    const Options shown{.model = kUnlit, .baseColor = {.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F}, .stencil = graphics3d::Material3D::Stencil{.front = {.pass = Device::StencilOperation::Replace}, .reference = 1}};
    const Options hidden{.model = kUnlit, .baseColor = {.r = 0.0F, .g = 1.0F, .b = 0.0F, .a = 1.0F}, .depthWrite = graphics3d::Material3D::DepthWrite::Never, .depthTest = graphics3d::Material3D::DepthTest::Farther, .stencil = graphics3d::Material3D::Stencil{.front = {.compare = Device::CompareFunction::NotEqual}, .reference = 1}, .renderOrder = 1};

    coverView(shown, 0.0F, 3.0F);
    static_cast<void>(world->add({.mesh = makeQuad(3.0F), .materials = {graphics3d::Material3D::create(hidden)}}));
    static_cast<void>(world->add({.mesh = makeQuad(2.0F), .materials = {graphics3d::Material3D::create(walls)}, .transform = placedAt({-1.0F, 0.0F, 1.0F})}));

    const graphics::Device::TargetLight light = readLight(3);
    expectLight(getLight(light, 42, 32), {1.0F, 0.0F, 0.0F}, 0.01F, 42, 32, "The surface beside the wall");
    expectLight(getLight(light, 22, 32), {0.0F, 1.0F, 0.0F}, 0.01F, 22, 32, "The silhouette through the wall");
    expectLight(getLight(light, 2, 32), {0.0F, 0.0F, 1.0F}, 0.01F, 2, 32, "The wall past the surface");
}

// The surface that a material graph gives, whose roughness its nodes compute from a parameter, takes the light of a sun and of the sky as the material of the engine with the same values does.
TEST_P(GpuMaterial3DTest, LightsTheSurfaceOfAMaterialGraphAsTheMaterialOfTheEngine) {
    constexpr math::Color kTint{0.9F, 0.5F, 0.2F, 1.0F};
    constexpr float kRoughness = 0.4F;
    const math::Vec3 toward{0.3F, 0.4F, 1.0F};
    coverView({.baseColor = kTint, .metallic = 0.25F, .roughness = kRoughness});
    addSun(toward);
    addSky();
    const graphics::Device::TargetLight expected = readLight(3);

    graphics3d::Material3D::Options options;
    options.shader = graphics::Shader::parse(core::EmbeddedFiles::getGraphSurfaceShader());
    graphics3d::Material3D material = graphics3d::Material3D::create(options);
    material.set("tint", getLinear(kTint));
    material.set("polish", kRoughness);
    world = std::make_shared<graphics3d::RenderWorld3D>();
    static_cast<void>(world->add({.mesh = makeQuad(20.0F), .materials = {material}, .transform = placedAt({})}));
    addSun(toward);
    addSky();
    const graphics::Device::TargetLight drawn = readLight(3);
    for (const std::array<int, 2>& pixel : kPixels) {
        expectLight(getLight(drawn, pixel[0], pixel[1]), getLight(expected, pixel[0], pixel[1]), 0.002F, pixel[0], pixel[1], "The surface of the graph");
    }
}

// A layer of a terrain in a middle gray takes the light of a sun and of the sky as a material of that base color does, whether its texture holds the gray as sRGB or as linear light, also when the material takes the other texture while the terrain stays the same.
TEST_P(GpuMaterial3DTest, LightsTheLayerOfATerrainAsAMaterialOfItsColor) {
    const math::Color gray = math::Color::fromHex(0x808080FFU);
    const math::Vec3 toward{0.3F, 0.4F, 1.0F};
    coverView({.baseColor = gray, .roughness = 1.0F});
    addSun(toward);
    addSky();
    const graphics::Device::TargetLight expected = readLight(3);

    graphics::Device& device = fixture->engine().getGraphics();
    graphics3d::Material3D::Options options;
    options.shader = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface("terrain");
    graphics3d::Material3D material = graphics3d::Material3D::create(options);
    constexpr graphics::Device::TextureData kLayer{.type = Device::TextureType::Array, .width = 1, .height = 1, .layers = 1};
    material.setTexture("terrain_normals", device.createTexture(kLayer, math::Color::white(), {.colorSpace = graphics::Texture::ColorSpace::Linear}));

    const auto terrain = std::make_shared<terrain3d::Terrain3D>(terrain3d::Terrain3D::Options{.resolution = 17, .size = 64.0F, .position = {-32.0F, 0.0F, -32.0F}, .chunkCells = 8, .layers = 1});
    terrain3d::TerrainSurface3D ground({.layers = {{.roughness = 1.0F, .normalStrength = 0.0F}}});
    world = std::make_shared<graphics3d::RenderWorld3D>();
    static_cast<void>(world->add({.mesh = makeQuad(20.0F), .materials = {material}, .transform = placedAt({})}));
    addSun(toward);
    addSky();
    for (const graphics::Texture::ColorSpace colorSpace : {graphics::Texture::ColorSpace::Srgb, graphics::Texture::ColorSpace::Linear}) {
        const math::Color stored = colorSpace == graphics::Texture::ColorSpace::Srgb ? gray : gray.getLinear();
        material.setTexture("terrain_colors", device.createTexture(kLayer, stored, {.colorSpace = colorSpace}));
        ground.update(device, terrain, material);
        const graphics::Device::TargetLight drawn = readLight(3);
        for (const std::array<int, 2>& pixel : kPixels) {
            expectLight(getLight(drawn, pixel[0], pixel[1]), getLight(expected, pixel[0], pixel[1]), 0.002F, pixel[0], pixel[1], core::EnumNames<graphics::Texture::ColorSpace>::name(colorSpace));
        }
    }
}

// The normals of a layer of a terrain that lean up its image lean toward negative z on flat ground, where the top of the image lies, and up on a cliff.
TEST_P(GpuMaterial3DTest, LeansTheNormalsOfATerrainUpTheImagesOfItsLayers) {
    constexpr std::array<std::uint8_t, 4> kLean{128, 191, 238, 255};
    const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(std::span(kLean))};
    graphics::Device& device = fixture->engine().getGraphics();
    constexpr graphics::Device::TextureData kLayer{.type = Device::TextureType::Array, .width = 1, .height = 1, .layers = 1};
    graphics3d::Material3D::Options options;
    options.shader = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface("terrain");
    graphics3d::Material3D material = graphics3d::Material3D::create(options);
    material.setTexture("terrain_colors", device.createTexture(kLayer, math::Color::white()));
    material.setTexture("terrain_normals", device.createTexture({.type = Device::TextureType::Array, .width = 1, .height = 1, .layers = 1, .levels = levels}, {.colorSpace = graphics::Texture::ColorSpace::Linear}));

    const auto terrain = std::make_shared<terrain3d::Terrain3D>(terrain3d::Terrain3D::Options{.resolution = 17, .size = 64.0F, .position = {-32.0F, 0.0F, -32.0F}, .chunkCells = 8, .layers = 1});
    terrain3d::TerrainSurface3D ground({.layers = {{.roughness = 1.0F}}});
    ground.update(device, terrain, material);
    struct Slope {
        std::string_view name;
        math::Vec3 facing;
        math::Vec3 up;
    };

    const std::array<Slope, 2> slopes{{{"The ground", math::Vec3::up(), {0.0F, 0.0F, -1.0F}}, {"The cliff", {0.0F, 0.0F, 1.0F}, math::Vec3::up()}}};
    for (const Slope& slope : slopes) {
        for (const float side : {1.0F, -1.0F}) {
            world = std::make_shared<graphics3d::RenderWorld3D>();
            static_cast<void>(world->add({.mesh = makeQuad(20.0F), .materials = {material}, .transform = placedAt({}, math::Quat::lookRotation(slope.facing * -1.0F, slope.up))}));
            addSun(slope.facing * 0.5F + slope.up * (side * std::sin(math::Math::kPi / 3.0F)));
            camera.position = slope.facing * 3.0F;
            camera.rotation = math::Quat::lookRotation(slope.facing * -1.0F, slope.up);
            const float seen = getLight(readLight(3), kSize / 2, kSize / 2).x;
            if (side > 0.0F) {
                EXPECT_NEAR(seen, std::cos(math::Math::kPi / 6.0F), 0.08F) << slope.name;
            } else {
                EXPECT_LT(seen, 0.03F) << slope.name;
            }
        }
    }
}

// A lamp brighter than the image of a view holds stays a light with an end: the bloom and the temporal antialiasing spread its glow, and no pixel turns into a number without end, which the curve of the view would show as a hole. A spark as bright that adds its light in front of the lamp keeps it so.
TEST_P(GpuMaterial3DTest, KeepsTheGlowOfALightPastTheBrightestOneOfTheImageFinite) {
    using Material = graphics3d::Material3D;
    camera.antialiasing = "temporal";
    camera.post.effects = {{"bloom"}};
    const Material::Options lamp{.baseColor = math::Color::black(), .emissiveColor = math::Color::white(), .emissiveStrength = 1e6F};
    coverView(lamp, 0.0F, 1.0F);

    Material::Options spark = lamp;
    spark.alphaMode = Material::AlphaMode::Blend;
    spark.blend = Material::Blend::Additive;
    for (const bool sparks : {false, true}) {
        if (sparks) {
            static_cast<void>(world->add({.mesh = makeQuad(0.5F), .materials = {Material::create(spark)}, .transform = placedAt({0.0F, 0.0F, 0.1F}, math::Quat::identity())}));
        }
        const graphics::Device::TargetLight light = readLight(4);
        EXPECT_TRUE(std::ranges::all_of(light.values, [](float value) { return std::isfinite(value); })) << (sparks ? "The lamp behind a spark" : "The lamp");
        EXPECT_GT(getLight(light, kSize / 2, kSize / 2).x, 100.0F);
    }
}

// A terrain of 16 layers shows the layers past the first ones, and a point where more layers meet than it blends shows the strongest ones: the first half of the layers is black and weighs less than the other half, whose gray lights the ground alone.
TEST_P(GpuMaterial3DTest, ShowsTheStrongestLayersOfATerrainOfManyLayers) {
    const math::Color gray = math::Color::fromHex(0x808080FFU);
    const math::Vec3 toward{0.3F, 0.4F, 1.0F};
    coverView({.baseColor = gray, .roughness = 1.0F});
    addSun(toward);
    addSky();
    const graphics::Device::TargetLight expected = readLight(3);

    graphics::Device& device = fixture->engine().getGraphics();
    graphics3d::Material3D::Options options;
    options.shader = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface("terrain");
    graphics3d::Material3D material = graphics3d::Material3D::create(options);
    constexpr std::size_t kLayers = terrain3d::TerrainSurface3D::kMaxLayers;
    std::array<std::uint8_t, kLayers * 4> colors{};
    std::ranges::fill(std::span(colors).last<kLayers * 2>(), std::uint8_t{0x80});
    const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(std::span(colors))};
    graphics::Device::TextureData shape{.type = Device::TextureType::Array, .width = 1, .height = 1, .layers = static_cast<int>(kLayers)};
    material.setTexture("terrain_normals", device.createTexture(shape, math::Color::white(), {.colorSpace = graphics::Texture::ColorSpace::Linear}));
    shape.levels = levels;
    material.setTexture("terrain_colors", device.createTexture(shape, {.mipmaps = false}));

    const auto terrain = std::make_shared<terrain3d::Terrain3D>(terrain3d::Terrain3D::Options{.resolution = 17, .size = 64.0F, .position = {-32.0F, 0.0F, -32.0F}, .chunkCells = 8, .layers = static_cast<int>(kLayers)});
    std::vector<std::uint8_t> weights(17U * 17U * kLayers);
    for (std::size_t index = 0; index < weights.size(); ++index) {
        weights[index] = index % kLayers < kLayers / 2 ? 10 : 20;
    }

    terrain->setWeights(weights);
    terrain3d::TerrainSurface3D ground({.layers = std::vector<terrain3d::TerrainSurface3D::Layer>(kLayers, {.roughness = 1.0F, .normalStrength = 0.0F})});
    world = std::make_shared<graphics3d::RenderWorld3D>();
    static_cast<void>(world->add({.mesh = makeQuad(20.0F), .materials = {material}, .transform = placedAt({})}));
    addSun(toward);
    addSky();
    ground.update(device, terrain, material);
    const graphics::Device::TargetLight drawn = readLight(3);
    for (const std::array<int, 2>& pixel : kPixels) {
        expectLight(getLight(drawn, pixel[0], pixel[1]), getLight(expected, pixel[0], pixel[1]), 0.002F, pixel[0], pixel[1], "The strongest layers of the terrain");
    }
}

// A panorama whose light grows evenly along each axis shows the light of every direction, across the seam where its two edges meet behind the camera too. The rows nearest to the poles hold one light over half a texel, which the larger tolerance there covers.
TEST_P(GpuMaterial3DTest, ShowsAPanoramaAroundTheWholeSphereWithoutASeam) {
    if (!fixture->engine().getGraphics().getGpu().getCapabilities().getFormat(Device::PixelFormat::Rgba16Float).mipmaps) {
        GTEST_SKIP() << "The device makes no mip levels of half floats, so it bakes no environments.";
    }

    const auto getSky = [](math::Vec3 direction) { return makeGray(2.0F) + direction * 1.5F; };
    constexpr int kWidth = 32;
    constexpr int kHeight = kWidth / 2;
    std::vector<float> texels;
    for (int row = 0; row < kHeight; ++row) {
        for (int column = 0; column < kWidth; ++column) {
            const float polar = (static_cast<float>(row) + 0.5F) / kHeight * math::Math::kPi;
            const float azimuth = ((static_cast<float>(column) + 0.5F) / kWidth - 0.5F) * 2.0F * math::Math::kPi;
            const math::Vec3 light = getSky({std::sin(polar) * std::sin(azimuth), std::cos(polar), -std::sin(polar) * std::cos(azimuth)});
            texels.insert(texels.end(), {light.x, light.y, light.z, 1.0F});
        }
    }

    float worst = 0.0F;
    float worstAtPoles = 0.0F;
    // clang-format off
    readPanorama(graphics::TextureImage::fromLight(kWidth, kHeight, std::move(texels), {.filter = graphics::Texture::Filter::Linear}), [&](math::Vec3 direction, float, math::Vec3 light) {
        const math::Vec3 miss = light - getSky(direction);
        float& largest = std::abs(direction.y) > 0.99F ? worstAtPoles : worst;
        largest = std::max({largest, std::abs(miss.x), std::abs(miss.y), std::abs(miss.z)});
    });
    // clang-format on

    EXPECT_LT(worst, 0.05F);
    EXPECT_LT(worstAtPoles, 0.12F);
}

// A sun of one texel in a panorama four times finer than the sky it bakes into keeps its light, wherever it falls between the pixels of the sky.
TEST_P(GpuMaterial3DTest, KeepsTheLightOfASmallSunOfALargePanorama) {
    if (!fixture->engine().getGraphics().getGpu().getCapabilities().getFormat(Device::PixelFormat::Rgba16Float).mipmaps) {
        GTEST_SKIP() << "The device makes no mip levels of half floats, so it bakes no environments.";
    }

    constexpr int kWidth = kSize * 16;
    constexpr int kHeight = kWidth / 2;
    constexpr float kLight = 10000.0F;
    constexpr std::array<std::array<int, 2>, 3> kSuns{{{600, 200}, {140, 180}, {41, 361}}};
    for (const std::array<int, 2>& sun : kSuns) {
        std::vector<float> texels(static_cast<std::size_t>(kWidth) * kHeight * 4, 0.0F);
        const std::size_t first = (static_cast<std::size_t>(sun[1]) * kWidth + static_cast<std::size_t>(sun[0])) * 4;
        std::fill_n(texels.begin() + static_cast<std::ptrdiff_t>(first), 3, kLight);

        const float top = static_cast<float>(sun[1]) / kHeight * math::Math::kPi;
        const float bottom = static_cast<float>(sun[1] + 1) / kHeight * math::Math::kPi;
        const float before = kLight * (std::cos(top) - std::cos(bottom)) * 2.0F * math::Math::kPi / kWidth;
        float after = 0.0F;
        readPanorama(graphics::TextureImage::fromLight(kWidth, kHeight, std::move(texels), {.filter = graphics::Texture::Filter::Linear}), [&after](math::Vec3, float solidAngle, math::Vec3 light) { after += light.x * solidAngle; });
        EXPECT_NEAR(after, before, before * 0.2F) << "The sun at the column " << sun[0] << " and the row " << sun[1] << ".";
    }
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuMaterial3DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);

} // namespace haylen::gpu
