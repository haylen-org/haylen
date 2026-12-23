#include "haylen/3d/lighting/Environment3D.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <format>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::lighting3d {

// The options of an environment, its number and the version of its last change.
struct Environment3D::State {
    Options options;
    std::uint32_t id = 0;
    std::uint32_t version = 1;

    // The numbers taken so far, from any thread that makes environments.
    static std::atomic<std::uint32_t> lastId;
};

std::atomic<std::uint32_t> Environment3D::State::lastId{0};

Environment3D Environment3D::create(const Options& options) {
    check(options);
    if (options.shader.isValid()) {
        options.values.check(options.shader);
    }

    auto made = std::make_shared<State>();
    made->options = options;
    made->id = ++State::lastId;
    return Environment3D(std::move(made));
}

void Environment3D::setOptions(const Options& value) {
    check(value);
    if (state->options == value) {
        return;
    }

    // The values that the environment holds stay by their names when the shader takes new contents, so only new ones have to fit it.
    const bool valuesChanged = value.shader != state->options.shader || value.values != state->options.values;
    if (value.shader.isValid() && valuesChanged) {
        value.values.check(value.shader);
    }

    state->options = value;
    ++state->version;
}

const Environment3D::Options& Environment3D::getOptions() const noexcept {
    return state->options;
}

void Environment3D::set(std::string_view name, std::span<const float> values) {
    if (state->options.values.set(requireShader(), name, values)) {
        ++state->version;
    }
}

void Environment3D::set(std::string_view name, math::Color value) {
    if (state->options.values.set(requireShader(), name, value)) {
        ++state->version;
    }
}

void Environment3D::setTexture(std::string_view name, graphics::Texture texture) {
    if (state->options.values.setTexture(requireShader(), name, std::move(texture))) {
        ++state->version;
    }
}

const graphics::Shader& Environment3D::requireShader() const {
    if (!state->options.shader.isValid()) {
        throw std::invalid_argument("The environment has no sky shader, so it has no uniforms or textures of its own. Give it a shader with the option \"shader\".");
    }

    return state->options.shader;
}

std::uint32_t Environment3D::getId() const noexcept {
    return state->id;
}

std::uint32_t Environment3D::getVersion() const noexcept {
    return state->version;
}

// The faces need one size, so the bake reads each at the same scale.
void Environment3D::checkFaces(const std::array<graphics::Texture, 6>& faces) {
    const int side = faces[0].isValid() ? faces[0].getWidth() : 0;
    for (const graphics::Texture& face : faces) {
        if (!face.isValid() || face.getType() != gpu::Device::TextureType::Flat || face.getWidth() != side || face.getHeight() != side) {
            throw std::invalid_argument("An environment with a sky of faces needs six square flat textures of one size, the faces +X, -X, +Y, -Y, +Z and -Z.");
        }

        if (face.getColorSpace() == graphics::Texture::ColorSpace::DisplayP3) {
            throw std::invalid_argument("The texture of the sky of an environment must hold linear light or colors of sRGB, not colors of Display P3.");
        }

        face.getResource()->requireFilterable("The texture of the sky of an environment");
    }
}

// The library of sky shaders declares both programs, keeps the first two bindings of uniform blocks and binds no storage buffer.
void Environment3D::checkShader(const Options& options) {
    const graphics::Shader& shader = options.shader;
    if (!shader.isValid()) {
        throw std::invalid_argument("An environment with the sky of a shader needs the shader of the sky.");
    }

    if (!shader.hasProgram("sky3d") || !shader.hasProgram("sky3d_bake")) {
        throw std::invalid_argument(std::format("The shader \"{}\" draws no sky. Compile it from a source that includes \"haylen/3d/sky3d.glsl\".", shader.getName()));
    }

    for (const graphics::Shader::Block& block : shader.getBlocks()) {
        if (block.slot < kFirstShaderBlock) {
            throw std::invalid_argument(std::format("The sky shader \"{}\" declares its uniform block \"{}\" at binding {}, which the library \"haylen/3d/sky3d.glsl\" keeps for the numbers of the view. Declare the uniform blocks of a sky from binding {}.", shader.getName(), block.name, block.slot, kFirstShaderBlock));
        }
    }

    for (const graphics::Shader::TextureSlot& texture : shader.getTextures()) {
        if (texture.multisampled) {
            throw std::invalid_argument(std::format("The sky shader \"{}\" declares the multisampled texture \"{}\", which no environment can bind. Declare it as a \"texture2D\".", shader.getName(), texture.name));
        }
    }

    if (!shader.getStorageBuffers().empty()) {
        throw std::invalid_argument(std::format("The sky shader \"{}\" reads the storage buffer \"{}\", which no environment can bind.", shader.getName(), shader.getStorageBuffers().front()));
    }
}

bool Environment3D::isFinite(const math::Color& color) noexcept {
    return std::isfinite(color.r) && std::isfinite(color.g) && std::isfinite(color.b) && std::isfinite(color.a);
}

void Environment3D::checkColors(const Options& options) {
    const std::array<math::Color, 7> colors{options.color, options.gradient.zenithColor, options.gradient.horizonColor, options.gradient.groundColor, options.atmosphere.groundColor, options.ambientColor, options.groundColor};
    if (!std::ranges::all_of(colors, &Environment3D::isFinite)) {
        throw std::invalid_argument("The colors of an environment must hold finite numbers.");
    }
}

void Environment3D::checkAtmosphere(const Atmosphere& atmosphere) {
    const std::array<std::pair<float, std::string_view>, 3> densities{{{atmosphere.airDensity, "air"}, {atmosphere.hazeDensity, "haze"}, {atmosphere.ozoneDensity, "ozone"}}};
    for (const auto& [value, name] : densities) {
        if (!std::isfinite(value) || value < 0.0F) {
            throw std::invalid_argument(std::format("The density of the {} of an atmosphere must be a finite number of at least 0.", name));
        }
    }

    const std::array<std::pair<math::Vec3, std::string_view>, 4> shares{{{atmosphere.airScattering, "air scattering"}, {atmosphere.hazeScattering, "haze scattering"}, {atmosphere.hazeAbsorption, "haze absorption"}, {atmosphere.ozoneAbsorption, "ozone absorption"}}};
    for (const auto& [value, name] : shares) {
        if (!value.isFinite() || std::min({value.x, value.y, value.z}) < 0.0F || std::max({value.x, value.y, value.z}) > 1.0F) {
            throw std::invalid_argument(std::format("The {} of an atmosphere must be the shares of red, green and blue light from 0 to 1 that a meter takes.", name));
        }
    }

    const std::array<std::pair<float, std::string_view>, 2> heights{{{atmosphere.airHeight, "air"}, {atmosphere.hazeHeight, "haze"}}};
    for (const auto& [value, name] : heights) {
        if (!std::isfinite(value) || value < 1.0F) {
            throw std::invalid_argument(std::format("The height of the {} of an atmosphere must be a finite number of at least 1 meter.", name));
        }
    }

    if (!std::isfinite(atmosphere.hazeAnisotropy) || std::abs(atmosphere.hazeAnisotropy) > kMaxAnisotropy) {
        throw std::invalid_argument(std::format("The haze anisotropy of an atmosphere must be a number from {} to {}.", -kMaxAnisotropy, kMaxAnisotropy));
    }

    if (!std::isfinite(atmosphere.planetRadius) || atmosphere.planetRadius < kMinPlanetRadius) {
        throw std::invalid_argument(std::format("The planet radius of an atmosphere must be a finite number of at least {} meters.", kMinPlanetRadius));
    }

    if (!std::isfinite(atmosphere.thickness) || atmosphere.thickness < kMinThickness || atmosphere.thickness > atmosphere.planetRadius) {
        throw std::invalid_argument(std::format("The thickness of an atmosphere must be a number of meters from {} to its planet radius.", kMinThickness));
    }

    if (!std::isfinite(atmosphere.seaLevel)) {
        throw std::invalid_argument("The sea level of an atmosphere must be a finite height in meters.");
    }
}

void Environment3D::checkClouds(const Options& options) {
    if (std::ranges::count_if(options.clouds, [](const std::optional<CloudLayer>& layer) { return layer && layer->isVolume(); }) > 1) {
        throw std::invalid_argument("An environment takes one layer of clouds with a thickness. Leave the thickness of the other layer at 0, which keeps it flat.");
    }

    for (const std::optional<CloudLayer>& layer : options.clouds) {
        if (!layer) {
            continue;
        }

        if (options.sky != Sky::Atmosphere) {
            throw std::invalid_argument("The layers of clouds of an environment need a sky of the kind \"atmosphere\", whose air, sun and moon light them.");
        }

        if (!isFinite(layer->color)) {
            throw std::invalid_argument("The color of a layer of clouds must hold finite numbers.");
        }

        const std::array<std::pair<float, std::string_view>, 3> shares{{{layer->coverage, "coverage"}, {layer->erosion, "erosion"}, {layer->shadow, "shadow"}}};
        for (const auto& [value, name] : shares) {
            if (!(value >= 0.0F && value <= 1.0F)) {
                throw std::invalid_argument(std::format("The {} of a layer of clouds must be a number from 0 to 1.", name));
            }
        }

        if (!std::isfinite(layer->density) || layer->density < 0.0F) {
            throw std::invalid_argument("The density of a layer of clouds must be a finite number of at least 0.");
        }

        if (!(layer->height > 0.0F && layer->height < options.atmosphere.thickness)) {
            throw std::invalid_argument("The height of a layer of clouds must be a number of meters above 0 and under the thickness of its atmosphere.");
        }

        if (!(layer->thickness >= 0.0F && layer->height + layer->thickness < options.atmosphere.thickness)) {
            throw std::invalid_argument("The thickness of a layer of clouds must be a number of meters of at least 0 whose top lies under the thickness of its atmosphere.");
        }

        if (!std::isfinite(layer->size) || layer->size < 1.0F) {
            throw std::invalid_argument("The size of the clouds of a layer must be a finite number of at least 1 meter.");
        }

        if (!layer->wind.isFinite()) {
            throw std::invalid_argument("The wind of a layer of clouds must be a finite velocity in meters per second.");
        }
    }
}

void Environment3D::checkGround(const Options& options) {
    if (!options.background.ground) {
        return;
    }

    if (options.sky == Sky::Gradient || options.sky == Sky::Atmosphere) {
        throw std::invalid_argument("The sky of a gradient or an atmosphere lies on no ground, since its ground is far away. The ground of a background needs another sky, such as a panorama.");
    }

    const Ground& ground = *options.background.ground;
    if (!ground.center.isFinite()) {
        throw std::invalid_argument("The center of the ground of a background must be a finite place.");
    }

    if (!std::isfinite(ground.radius) || ground.radius < 1.0F || !(ground.height > 0.0F && ground.height < ground.radius)) {
        throw std::invalid_argument("The ground of a background needs a radius of at least 1 meter and a height above 0 and under its radius.");
    }
}

void Environment3D::check(const Options& options) {
    const graphics::Texture& texture = options.texture;
    if (options.sky == Sky::Panorama && (!texture.isValid() || texture.getType() != gpu::Device::TextureType::Flat)) {
        throw std::invalid_argument("An environment with a panorama sky needs a flat texture of the panorama, twice as wide as it is tall.");
    }

    if (options.sky == Sky::Cube && (!texture.isValid() || texture.getType() != gpu::Device::TextureType::Cube)) {
        throw std::invalid_argument("An environment with a cube sky needs a cube texture of six faces.");
    }

    if (options.sky == Sky::Panorama || options.sky == Sky::Cube) {
        texture.getResource()->requireFilterable("The texture of the sky of an environment");
    }

    if (options.sky == Sky::Faces) {
        checkFaces(options.faces);
    }

    if (options.sky == Sky::Shader) {
        checkShader(options);
    }

    checkColors(options);
    if (!std::isfinite(options.lightInterval) || options.lightInterval < 0.0F) {
        throw std::invalid_argument("The light interval of an environment must be a finite number of seconds of at least 0.");
    }

    const bool readsTexture = options.sky == Sky::Panorama || options.sky == Sky::Cube;
    if (readsTexture && texture.getColorSpace() == graphics::Texture::ColorSpace::DisplayP3) {
        throw std::invalid_argument("The texture of the sky of an environment must hold linear light or colors of sRGB, not colors of Display P3.");
    }

    const std::array<std::pair<float, std::string_view>, 5> intensities{{{options.intensity, "intensity"}, {options.starIntensity, "star intensity"}, {options.ambientIntensity, "ambient intensity"}, {options.reflectionIntensity, "reflection intensity"}, {options.background.intensity, "background intensity"}}};
    for (const auto& [value, name] : intensities) {
        if (!std::isfinite(value) || value < 0.0F) {
            throw std::invalid_argument(std::format("The {} of an environment must be a finite number of at least 0.", name));
        }
    }

    const std::array<float, 2> lengths{options.rotation.getLength(), options.background.rotation.getLength()};
    if (!std::ranges::all_of(lengths, [](float length) { return std::isfinite(length) && std::abs(length - 1.0F) <= kRotationTolerance; })) {
        throw std::invalid_argument("The rotation of an environment and the rotation of its background must be quaternions of length one.");
    }

    if (!std::isfinite(options.background.blur) || options.background.blur < 0.0F || options.background.blur > 1.0F) {
        throw std::invalid_argument("The blur of the background of an environment must be a number from 0, sharp, to 1, as blurred as the roughest reflection.");
    }

    checkGround(options);
    if (!std::ranges::all_of(options.ambientHarmonics, [](const math::Vec3& value) { return value.isFinite(); })) {
        throw std::invalid_argument("The ambient harmonics of an environment must be nine vectors of finite numbers.");
    }

    checkAtmosphere(options.atmosphere);
    checkClouds(options);
    if (options.resolution < kMinResolution || options.resolution > kMaxResolution || !std::has_single_bit(static_cast<unsigned>(options.resolution))) {
        throw std::invalid_argument(std::format("The resolution of an environment must be a power of 2 from {} to {}, the side of the faces of the cube that its sky bakes into.", kMinResolution, kMaxResolution));
    }
}

} // namespace haylen::lighting3d
