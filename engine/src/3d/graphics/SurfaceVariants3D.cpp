#include "3d/graphics/SurfaceVariants3D.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <format>
#include <stdexcept>

#include "3d/graphics/ShadowPlanner3D.hpp"
#include "3d/graphics/SurfaceNeeds3D.hpp"
#include "3d/graphics/WorldEffects3D.hpp"
#include "core/EmbeddedFiles.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/3d/graphics/MaterialGraph3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics3d {

// Textures reach the standard surface only from a mesh with texture coordinates, or along the projection of a material that projects them, normals and the textures past the base color only a lit surface, and tangents only those textures and the layers that read texture coordinates. The textures past the base color read the base color texture too, a white one for a material without it. The maps and the flakes of the layers read the texture coordinates too. A lit surface that projects its textures on a mesh without texture coordinates reads every texture of its material, so its programs stay few. A surface that transmits in its view reads the shadows and the light of the screen of its view whatever they hold, and all its textures once it has one, so the programs of transmission stay few, and they cut its alpha without a mask. A surface shader of its own takes every attribute that its mesh has, lit or unlit, since its hooks may read any of them, and tangents with normals.
std::uint64_t SurfaceVariants3D::getPipelineBits(const Mesh3D& mesh, const Material3D& material, bool shadowed, bool transmits) noexcept {
    const Material3D::Options& options = material.getOptions();
    const bool coordinates = mesh.has(MeshData3D::Semantic::Uv0);
    const bool lit = Material3D::isLit(options.model);
    const bool shaded = material.hasShader();
    const bool projected = !shaded && !coordinates && options.projection != Material3D::Projection::Uv;
    const bool simple = Material3D::isSimple(options.model);
    const bool display = !shaded && Material3D::isDisplay(options);
    if (simple || display) {
        return getPlainBits(mesh, material, shadowed) | (simple ? SurfaceBits3D::kSimpleBit | SurfaceBits3D::kLitBit : SurfaceBits3D::kDisplayBit) | getMeshBits(mesh, options);
    }

    const bool stretched = options.anisotropy > 0.0F || options.model == Material3D::Model::Hair;
    const bool layered = !shaded && lit && coordinates && (options.mapTexture.isValid() || options.flakes > 0.0F || stretched);
    const bool displaced = material.isDisplaced();
    const bool maps = !shaded && lit && coordinates && (material.hasSurfaceTextures() || displaced || (transmits && (options.baseColorTexture.isValid() || layered)));
    std::uint64_t variant = (projected ? SurfaceBits3D::kProjectedBit : 0U) | (displaced ? SurfaceBits3D::kDisplacedBit | SurfaceBits3D::kNormalBit : 0U);
    if (coordinates && (shaded || options.baseColorTexture.isValid() || maps || layered || material.hasExtendedAlpha())) {
        variant |= SurfaceBits3D::kTextureBit;
    }

    if (shaded && mesh.has(MeshData3D::Semantic::Normal)) {
        variant |= SurfaceBits3D::kNormalBit | (mesh.has(MeshData3D::Semantic::Tangent) ? SurfaceBits3D::kTangentBit : 0U);
    }

    if (lit) {
        variant |= SurfaceBits3D::kLitBit;
        if (mesh.has(MeshData3D::Semantic::Normal)) {
            variant |= SurfaceBits3D::kNormalBit;
        }

        if (shadowed || transmits) {
            variant |= SurfaceBits3D::kShadowBit;
        }

        if (transmits) {
            variant |= SurfaceBits3D::kTransmissionBit | SurfaceBits3D::kOcclusionBit;
        }
    }

    if (maps) {
        variant |= SurfaceBits3D::kMapsBit;
    }

    if ((maps || layered) && (variant & SurfaceBits3D::kNormalBit) != 0 && mesh.has(MeshData3D::Semantic::Tangent)) {
        variant |= SurfaceBits3D::kTangentBit;
    }

    if (mesh.has(MeshData3D::Semantic::Color)) {
        variant |= SurfaceBits3D::kColorBit;
    }

    if (!transmits && DrawItem3D::isMasked(options)) {
        variant |= SurfaceBits3D::kMaskBit;
    }

    return variant | getMeshBits(mesh, options);
}

// The cheap models and the models without lights compile fewer variants than the lit one. They read their textures alone or together, never tangents, and the maps of their material on a mesh with normals and texture coordinates, as `checkCoordinates` asks. A surface without lights reads the normal texture alone past the base color.
std::uint64_t SurfaceVariants3D::getPlainBits(const Mesh3D& mesh, const Material3D& material, bool shadowed) noexcept {
    const Material3D::Options& options = material.getOptions();
    const bool lit = Material3D::isLit(options.model);
    const bool normals = mesh.has(MeshData3D::Semantic::Normal);
    std::uint64_t variant = (normals ? SurfaceBits3D::kNormalBit : 0U) | (lit && shadowed ? SurfaceBits3D::kShadowBit : 0U) | (mesh.has(MeshData3D::Semantic::Color) ? SurfaceBits3D::kColorBit : 0U);
    if (DrawItem3D::isMasked(options)) {
        variant |= SurfaceBits3D::kMaskBit;
    }

    if (material.isDisplaced()) {
        variant |= SurfaceBits3D::kDisplacedBit;
    }

    if (mesh.has(MeshData3D::Semantic::Uv0)) {
        const bool surface = lit ? material.hasSurfaceTextures() : options.normalTexture.isValid();
        const bool maps = surface || material.hasExtensions() || (!normals && options.baseColorTexture.isValid());
        variant |= maps ? SurfaceBits3D::kMapsBit | SurfaceBits3D::kTextureBit : (options.baseColorTexture.isValid() ? SurfaceBits3D::kTextureBit : 0U);
    }

    return variant;
}

// The layout of the vertices of the mesh, the sides that the material draws and the skin and morph targets of the mesh, which name a pipeline besides the features of its variant.
std::uint64_t SurfaceVariants3D::getMeshBits(const Mesh3D& mesh, const Material3D::Options& options) noexcept {
    std::uint32_t attributes = 0;
    for (std::size_t index = 0; index < Mesh3D::kAttributes.size(); ++index) {
        if (mesh.has(Mesh3D::kAttributes[index])) {
            attributes |= 1U << index;
        }
    }

    const std::uint32_t sided = options.doubleSided ? 1U : 0U;
    const std::uint32_t layout = mesh.getLayout() == Mesh3D::Layout::SeparatePositions ? 1U : 0U;
    const std::uint32_t wide = mesh.getIndexType() == gpu::Device::IndexType::Uint32 ? 1U : 0U;
    return (sided << 8U) | (layout << 9U) | (attributes << 10U) | (wide << 16U) | DrawItem3D::getDeformBits(mesh);
}

// The base color texture reaches a surface along its texture coordinates or along its projection, and the textures past it reach a lit surface with the maps of its material or a lit surface that projects them.
bool SurfaceVariants3D::readsBaseColor(std::uint64_t bits) noexcept {
    return (bits & (SurfaceBits3D::kTextureBit | SurfaceBits3D::kProjectedBit)) != 0;
}

bool SurfaceVariants3D::readsSurfaceTextures(std::uint64_t bits) noexcept {
    return (bits & SurfaceBits3D::kMapsBit) != 0 || ((bits & SurfaceBits3D::kProjectedBit) != 0 && (bits & SurfaceBits3D::kLitBit) != 0);
}

// A surface of the G-buffer takes the normals of its mesh, or the normal of each face, and only a masked standard surface reads the alpha of its texture and of its vertex colors, while a surface shader of its own takes every attribute of its mesh, since its hook may turn its normal by them.
std::uint64_t SurfaceVariants3D::getSurfaceBits(const Mesh3D& mesh, const Material3D& material, std::uint64_t pipelineBits) noexcept {
    std::uint64_t variant = mesh.has(MeshData3D::Semantic::Normal) ? SurfaceBits3D::kNormalBit : 0U;
    if (material.hasShader()) {
        if ((variant & SurfaceBits3D::kNormalBit) != 0 && mesh.has(MeshData3D::Semantic::Tangent)) {
            variant |= SurfaceBits3D::kTangentBit;
        }

        return variant | (pipelineBits & (SurfaceBits3D::kTextureBit | SurfaceBits3D::kColorBit | SurfaceBits3D::kMaskBit | SurfaceBits3D::kLayoutBits | SurfaceBits3D::kDeformBits));
    }

    if (material.isDisplaced()) {
        variant |= SurfaceBits3D::kDisplacedBit | SurfaceBits3D::kExtensionsBit | SurfaceBits3D::kTextureBit | SurfaceBits3D::kNormalBit;
    }

    if ((pipelineBits & SurfaceBits3D::kMaskBit) != 0) {
        variant |= SurfaceBits3D::kMaskBit | (pipelineBits & (SurfaceBits3D::kTextureBit | SurfaceBits3D::kProjectedBit | SurfaceBits3D::kColorBit)) | (material.hasExtendedAlpha() ? SurfaceBits3D::kExtensionsBit : 0U);
    }

    return variant | (pipelineBits & (SurfaceBits3D::kLayoutBits | SurfaceBits3D::kDeformBits));
}

// The revealage of a standard surface reads the alpha of its texture and of its vertex colors, and a surface shader of its own takes every attribute of its mesh.
std::uint64_t SurfaceVariants3D::getRevealBits(const Mesh3D& mesh, const Material3D& material, std::uint64_t pipelineBits) noexcept {
    const std::uint64_t variant = pipelineBits & (SurfaceBits3D::kTextureBit | SurfaceBits3D::kProjectedBit | SurfaceBits3D::kColorBit | SurfaceBits3D::kLayoutBits | SurfaceBits3D::kDeformBits);
    if (!material.hasShader()) {
        return variant | (material.hasExtendedAlpha() ? SurfaceBits3D::kExtensionsBit : 0U) | (material.isDisplaced() ? SurfaceBits3D::kDisplacedBit | SurfaceBits3D::kNormalBit : 0U);
    }

    if (!mesh.has(MeshData3D::Semantic::Normal)) {
        return variant;
    }

    return variant | SurfaceBits3D::kNormalBit | (mesh.has(MeshData3D::Semantic::Tangent) ? SurfaceBits3D::kTangentBit : 0U);
}

// The caster bits of the shadow planner as the bits of the variants of the surface program.
std::uint64_t SurfaceVariants3D::getCasterVariant(std::uint32_t casterBits) noexcept {
    std::uint64_t variant = 0;
    if ((casterBits & ShadowPlanner3D::kTextureBit) != 0) {
        variant |= SurfaceBits3D::kTextureBit;
    }

    if ((casterBits & ShadowPlanner3D::kColorBit) != 0) {
        variant |= SurfaceBits3D::kColorBit;
    }

    if ((casterBits & ShadowPlanner3D::kMaskBit) != 0) {
        variant |= SurfaceBits3D::kMaskBit;
    }

    if ((casterBits & ShadowPlanner3D::kExtensionsBit) != 0) {
        variant |= SurfaceBits3D::kExtensionsBit;
    }

    if ((casterBits & ShadowPlanner3D::kProjectedBit) != 0) {
        variant |= SurfaceBits3D::kProjectedBit;
    }

    // A caster whose positions a compute program bent reads them in the place of its skin and its morph targets.
    if ((casterBits & ShadowPlanner3D::kPreskinnedBit) != 0) {
        variant |= SurfaceBits3D::kPreskinnedBit;
    } else {
        variant |= (casterBits & ShadowPlanner3D::kSkinBit) != 0 ? SurfaceBits3D::kSkinBit : 0U;
        variant |= (casterBits & ShadowPlanner3D::kMorphBit) != 0 ? SurfaceBits3D::kMorphBit : 0U;
    }

    if ((casterBits & ShadowPlanner3D::kMomentsBit) != 0) {
        variant |= SurfaceBits3D::kDepthMomentsBit;
    }

    if ((casterBits & ShadowPlanner3D::kTransmittanceBit) != 0) {
        variant |= SurfaceBits3D::kTransmittanceBit;
    }

    if ((casterBits & ShadowPlanner3D::kCausticsBit) != 0) {
        variant |= SurfaceBits3D::kCausticsBit;
    }

    if ((casterBits & ShadowPlanner3D::kNormalBit) != 0) {
        variant |= SurfaceBits3D::kNormalBit;
    }

    if ((casterBits & ShadowPlanner3D::kTangentBit) != 0) {
        variant |= SurfaceBits3D::kTangentBit;
    }

    if ((casterBits & ShadowPlanner3D::kStereoBit) != 0) {
        variant |= SurfaceBits3D::kStereoBit;
    }

    if ((casterBits & ShadowPlanner3D::kDisplacedBit) != 0) {
        variant |= SurfaceBits3D::kDisplacedBit;
    }

    return variant;
}

const graphics::Shader& SurfaceVariants3D::getSurfaceShader(const Material3D& material) const noexcept {
    return material.hasShader() ? material.getOptions().shader : *meshShader;
}

// The features of a variant follow the order that its shader declares them in, which the packages name their variants by. The standard surface reads its texture coordinates through its maps once it has them. A surface shader of its own reads the attributes of the mesh that its variants take, so the variant takes the most of the normals, tangents, texture coordinates and colors of the mesh that a variant of the shader takes, as a program leaves out the attributes it does not read.
std::string SurfaceVariants3D::getVariant(const graphics::Shader& shader, std::uint64_t bits, Pass pass) const {
    std::vector<std::string_view> features;
    std::optional<std::string> variant = findNearestVariant(shader, bits, pass, features);
    checkTakenFeatures(shader, features);
    if (variant) {
        checkLibrary(shader, *variant);
        return std::move(*variant);
    }

    std::string names;
    for (const std::string_view feature : features) {
        names += names.empty() ? std::format("\"{}\"", feature) : std::format(", \"{}\"", feature);
    }

    // A variant that the features of 3D of the app leave out of its package names the feature to declare.
    if (const std::optional<std::string_view> missing = shared.shaders.getFeatures().findMissing(features)) {
        throw std::invalid_argument(shared.shaders.getFeatures().describeMissing(*missing));
    }

    // Every app keeps the lit variants of a surface, so a surface whose lines name them and whose package lacks them reads the extensions of the material in each one, which the app left out.
    const std::vector<std::string_view> declared = shader.getFeatures();
    const std::vector<std::string_view> taken = shader.getTakenFeatures();
    const bool losesLight = std::ranges::find(features, "lit") != features.end() && std::ranges::find(declared, "lit") == declared.end() && std::ranges::find(taken, "lit") != taken.end();
    if (losesLight) {
        checkTakenFeatures(shader, {kExtensionsFeature});
    }

    if (const std::optional<std::string_view> package = shared.shaders.findName(shader)) {
        throw std::invalid_argument(SurfaceNeeds3D::describe(*package, shader, features));
    }

    if (names.empty()) {
        names = "\"none\"";
    }

    const std::string program = getProgram(shader);

    // Only the shadows draw a surface whose shader has no caster at all, and most such surfaces, such as a sky, cast none.
    const bool casts = pass != Pass::Caster || std::ranges::find(declared, Material3D::kCasterFeature) != declared.end();
    const std::string_view advice = casts ? "Add them" : "If the surface should cast no shadow, such as a sky, set \"castsShadows\" to \"false\" on its instance. Otherwise add them";
    throw std::invalid_argument(std::format("The shader \"{}\" has no variant with the features {}, which a draw of its material needs. {} to its \"@variants {}\" lines, or leave those lines out to take the variants of \"haylen/3d/{}.glsl\".", shader.getName(), names, advice, program, program));
}

// The package of a surface shader of its own tells the features that its variants take, so a draw that asks for one that its material graph or the app leaves out names that feature, also where a variant without an attribute of the mesh, such as its colors, would draw another image.
void SurfaceVariants3D::checkTakenFeatures(const graphics::Shader& shader, const std::vector<std::string_view>& asked) const {
    if (meshShader && shader == *meshShader) {
        return;
    }

    std::vector<std::string_view> needed;
    for (const std::string_view feature : shader.getTakenFeatures()) {
        if (std::ranges::find(asked, feature) != asked.end()) {
            needed.push_back(feature);
        }
    }

    const Features3D& kept = shared.shaders.getFeatures();
    if (const std::optional<std::vector<std::string_view>> names = shader.getGraphFeatures()) {
        const std::string graph = std::format("{}{}", shader.getName(), MaterialGraph3D::kExtension);
        const Features3D named = Features3D::of(*names, std::format("The \"features\" of the material graph \"{}\"", graph));
        if (const std::optional<std::string_view> missing = named.findMissing(needed, kept)) {
            throw std::invalid_argument(kept.describeMissingInGraph(*missing, graph));
        }
    }

    if (const std::optional<std::string_view> missing = kept.findMissing(needed)) {
        throw std::invalid_argument(kept.describeMissing(*missing, shader.getName()));
    }

    // The code of a surface that reads an attribute which none of its own variants takes would draw as if the mesh had none.
    const std::vector<std::string_view> declared = shader.getFeatures();
    for (const auto& [feature, attribute] : kReadAttributes) {
        if (std::ranges::find(needed, feature) != needed.end() && std::ranges::find(declared, feature) == declared.end()) {
            throw std::invalid_argument(std::format("The shader \"{}\" reads the {} of its mesh, which none of its variants takes, so the surface would draw without them. Add \"[{}]\" to its \"@variants {}\" lines.", shader.getName(), attribute, feature, getProgram(shader)));
        }
    }
}

// The variant with the features of the bits, or, for a surface shader of its own, the variant that leaves out the fewest attributes of the mesh, with the features that the bits asked for.
std::optional<std::string> SurfaceVariants3D::findNearestVariant(const graphics::Shader& shader, std::uint64_t bits, Pass pass, std::vector<std::string_view>& asked) const {
    if (std::optional<std::string> variant = findVariant(shader, bits, pass, asked)) {
        return variant;
    }

    constexpr std::uint32_t kAttributeBits = SurfaceBits3D::kNormalBit | SurfaceBits3D::kTangentBit | SurfaceBits3D::kTextureBit | SurfaceBits3D::kColorBit;
    const bool standard = meshShader && shader == *meshShader;
    const std::uint32_t attributes = standard ? 0U : static_cast<std::uint32_t>(bits & kAttributeBits);
    std::vector<std::string_view> fewer;
    for (int count = 1; count <= std::popcount(attributes); ++count) {
        for (std::uint64_t dropped = 1; dropped <= attributes; ++dropped) {
            if ((dropped & ~std::uint64_t{attributes}) != 0 || std::popcount(dropped) != count) {
                continue;
            }

            if (std::optional<std::string> variant = findVariant(shader, bits & ~dropped, pass, fewer)) {
                return variant;
            }
        }
    }

    return std::nullopt;
}

// The renderer fills the bindings of the shader library itself, so a variant of a surface shader compiled with another version of the library never reaches the device. The surface shaders of the engine that the app carries and the package `library3d`, which holds the blocks that none of them reads, were compiled with the library of the engine and tell its bindings for the language of the device.
void SurfaceVariants3D::checkLibrary(const graphics::Shader& shader, std::string_view variant) const {
    if (!shader.sharesLibraryWith(shared.device, variant, librarySurfaces)) {
        throw std::invalid_argument(std::format("The shader \"{}\" was compiled with another version of the shader library. Run the app with \"haylen app run\", which compiles its shaders again.", shader.getName()));
    }
}

// The variant of the shader with exactly the features of the bits in the pass, after the check that the app declared the features of 3D it needs, with the features it asked for, which the sentence of a missing variant names.
std::optional<std::string> SurfaceVariants3D::findVariant(const graphics::Shader& shader, std::uint64_t bits, Pass pass, std::vector<std::string_view>& asked) const {
    asked.clear();
    if (pass == Pass::Additive) {
        asked.emplace_back("additive");
    } else if (pass == Pass::Surfaces) {
        asked.emplace_back("gbuffer");
    } else if (pass == Pass::Reveal) {
        asked.emplace_back("reveal");
    } else if (pass == Pass::Caster) {
        asked.emplace_back(Material3D::kCasterFeature);
    } else if (pass == Pass::Outline) {
        asked.emplace_back("outline");
    }

    // The standard surface draws the extensions of every material that has them, while a surface shader of its own gives them only where its variants take them.
    const std::vector<std::string_view> declared = shader.getFeatures();
    const bool standard = meshShader && shader == *meshShader;
    const bool layered = standard || std::ranges::find(declared, kExtensionsFeature) != declared.end();

    // Every variant of a source that cuts its points by its coverage hook cuts those of a mask too, so such a source may declare no mask.
    const bool cuts = std::ranges::find(declared, kCoverageFeature) != declared.end() && std::ranges::find(declared, kMaskFeature) == declared.end();
    if (pass == Pass::Caster) {
        for (const auto& [bit, feature] : kCasterBits) {
            if ((bits & bit) != 0) {
                asked.push_back(feature);
            }
        }
    } else if ((bits & SurfaceBits3D::kWorldEffectsBit) != 0) {
        asked.push_back(kWorldEffectsFeature);
    } else if ((bits & SurfaceBits3D::kLampShadowsBit) != 0) {
        // A source whose variants take the effects of the world and no lamp shadows draws those shadows through the effects.
        const std::vector<std::string_view> taken = shader.getTakenFeatures();
        const bool reads = std::ranges::find(taken, kLampShadowsFeature) != taken.end() || std::ranges::find(taken, kWorldEffectsFeature) == taken.end();
        asked.push_back(reads ? kLampShadowsFeature : kWorldEffectsFeature);
    }

    for (const auto& [bit, feature] : kFeatureBits) {
        const bool readThroughMaps = bit == SurfaceBits3D::kTextureBit && (bits & SurfaceBits3D::kMapsBit) != 0;
        const bool unlayered = bit == SurfaceBits3D::kExtensionsBit && !layered;
        const bool covered = bit == SurfaceBits3D::kMaskBit && cuts;
        if ((bits & bit) != 0 && !readThroughMaps && !unlayered && !covered) {
            asked.push_back(feature);
        }
    }

    // A source whose variants write the depth of the points that its hook moves writes it in every pass, a source whose variants cut its points by its coverage hook cuts them in every pass, a source whose variants draw in shells draws them in every pass, a source whose variants read the barycentric coordinates of the mesh reads them in every pass, and a source whose variants reflect the lights by its light hook does so wherever it is lit.
    if (std::ranges::find(declared, kFragmentDepth) != declared.end()) {
        asked.push_back(kFragmentDepth);
    }
    if (std::ranges::find(declared, kCoverageFeature) != declared.end()) {
        asked.push_back(kCoverageFeature);
    }
    if (std::ranges::find(declared, Material3D::kShellsFeature) != declared.end()) {
        asked.push_back(Material3D::kShellsFeature);
    }
    if (std::ranges::find(declared, Material3D::kBarycentricFeature) != declared.end()) {
        asked.push_back(Material3D::kBarycentricFeature);
    }
    if (std::ranges::find(declared, kLightingFeature) != declared.end() && std::ranges::find(asked, "lit") != asked.end()) {
        asked.push_back(kLightingFeature);
    }

    std::vector<std::string_view> features;
    for (const std::string_view feature : declared) {
        if (std::ranges::find(asked, feature) != asked.end()) {
            features.push_back(feature);
        }
    }

    if (features.size() != asked.size()) {
        return std::nullopt;
    }

    std::optional<std::string> variant = shader.findVariant(getProgram(shader), features);
    if (!variant) {
        return std::nullopt;
    }

    if (const std::optional<std::string_view> missing = shared.shaders.getFeatures().findMissing(features)) {
        throw std::invalid_argument(shared.shaders.getFeatures().describeMissing(*missing));
    }

    return variant;
}

// The program of a shader of a material, the surface program or the program of a raw shader.
std::string SurfaceVariants3D::getProgram(const graphics::Shader& shader) {
    std::vector<std::string> programs = shader.getSourcePrograms();
    return std::move(programs.front());
}

void SurfaceVariants3D::loadSurfaces() {
    meshShader = shared.shaders.get("mesh3d");
    librarySurfaces.push_back(*meshShader);
    librarySurfaces.push_back(graphics::Shader::parse(core::EmbeddedFiles::getLibrary3DShader()));
    if (shared.shaders.getFeatures().has(Features3D::kContours)) {
        contourShader = shared.shaders.get("contour3d");
        librarySurfaces.push_back(*contourShader);
    }

    if (shared.shaders.getFeatures().has(Features3D::kWireframes)) {
        wireShader = shared.shaders.get("wire3d");
        librarySurfaces.push_back(*wireShader);
    }

    for (const auto& [name, package] : Shaders3D::kSurfaces) {
        if (!shared.shaders.getFeatures().findMissingPackage(package)) {
            librarySurfaces.push_back(shared.shaders.getDeclared(package));
        }
    }
}

void SurfaceVariants3D::collectSubstitutes() {
    substitutes.collect(shared.frame);
}

// The views cull in parallel, so the materials of the contours and the wireframes that they list take their changes after it, on the frame thread.
void SurfaceVariants3D::prepareLines(const ViewState3D& view) const {
    const RenderWorld3D::Instances instances = view.world->getInstances();
    for (const DrawItem3D& draw : view.draws) {
        if (draw.part == DrawItem3D::Part::Surface) {
            continue;
        }

        const Material3D& material = DrawItem3D::getPartedMaterial(view, instances, draw);
        if (draw.part == DrawItem3D::Part::Wireframe) {
            if (!wireShader) {
                throw std::invalid_argument(shared.shaders.getFeatures().describeMissing(Features3D::kWireframes));
            }

            if (!instances.meshes[draw.place].getBarycentrics().isValid()) {
                throw std::invalid_argument("The wireframe of a material finds the edges of the triangles by the barycentric coordinates of the mesh it draws, which the mesh lacks. Give them to the data of the mesh with \"meshTools.addBarycentrics\", load its model with the option \"barycentrics\", or set the wireframe width of the material to 0.");
            }

            material.prepareWireframe(*wireShader);
            continue;
        }

        if (!contourShader) {
            throw std::invalid_argument(shared.shaders.getFeatures().describeMissing(Features3D::kContours));
        }

        const Mesh3D& mesh = instances.meshes[draw.place];
        if (!mesh.has(MeshData3D::Semantic::Normal) && !mesh.getContourNormals().isValid()) {
            throw std::invalid_argument("The contour of a material moves the vertices of the mesh it draws out along their normals, which the mesh lacks. Give the mesh normals, or set the contour width of the material to 0.");
        }

        material.prepareContour(*contourShader);
    }
}

// A pick cuts a blended surface of the standard material by its alpha, which only the variants that cut a masked surface read from its textures and the colors of its mesh.
std::uint64_t SurfaceVariants3D::getMaskBits(const ViewState3D& view, const DrawItem3D& draw, const Mesh3D& mesh, const Material3D& material, const MaskInk3D& ink) noexcept {
    const bool cuts = ink.texel != MaskInk3D::Texel::None && material.getOptions().alphaMode == Material3D::AlphaMode::Blend && !material.hasShader();
    const std::uint64_t pipelineBits = getPipelineBits(mesh, material, false, false);
    return getSurfaceBits(mesh, material, cuts && (pipelineBits & (SurfaceBits3D::kTextureBit | SurfaceBits3D::kProjectedBit | SurfaceBits3D::kColorBit)) != 0 ? pipelineBits | SurfaceBits3D::kMaskBit : pipelineBits) | DrawItem3D::getDrawBits(draw, mesh) | (draw.clips != 0 ? SurfaceBits3D::kMaskBit : 0U) | ViewState3D::getViewBits(view);
}

// A surface shader of the app gives its base color through its variant without light, where it has one, and no other value.
const Material3D* SurfaceVariants3D::findSubstitute(const ViewState3D& view, const DrawItem3D& draw, const Mesh3D& mesh, const Material3D& material) {
    const Material3D* const substitute = substitutes.find(material, mesh, view.debugView, shared.shaders.get("values3d"), shared.frame);
    if (!material.hasShader()) {
        return substitute;
    }

    const graphics::Shader& shader = getSurfaceShader(material);
    if (substitute != nullptr && hasVariant(shader, getColorBits(view, draw, mesh, *substitute) & SurfaceBits3D::kMeshVariantBits, Pass::View)) {
        return substitute;
    }

    noteDebugShader(view, shader, {});
    return nullptr;
}

bool SurfaceVariants3D::hasVariant(const graphics::Shader& shader, std::uint64_t bits, Pass pass) {
    if (meshShader && shader == *meshShader) {
        return true;
    }

    const std::shared_ptr<graphics::ShaderResource>& resource = shader.getResource();
    const std::uint32_t version = shader.getVersion();
    // clang-format off
    const auto found = std::ranges::find_if(knownVariants, [&](const KnownVariant& entry) {
        return entry.bits == bits && entry.pass == pass && entry.version == version && entry.resource.lock() == resource;
    });
    // clang-format on
    if (found != knownVariants.end()) {
        return found->draws;
    }

    std::vector<std::string_view> asked;
    const bool draws = findNearestVariant(shader, bits, pass, asked).has_value();
    std::erase_if(knownVariants, [](const KnownVariant& entry) { return entry.resource.expired(); });
    knownVariants.push_back({.resource = resource, .version = version, .bits = bits, .pass = pass, .draws = draws});
    return draws;
}

// The surfaces of a shader of the app reach a debug view through a variant of the feature, and through one without light for the base color, while the other values come from the standard material alone. The bake of an impostor asked for the variants that it needs before it started.
void SurfaceVariants3D::noteDebugShader(const ViewState3D& view, const graphics::Shader& shader, std::string_view feature) {
    if (view.impostor) {
        return;
    }

    const DebugView3D debug = view.debugView;
    const std::string& name = shader.getName();
    if (std::ranges::any_of(notedShaders, [&](const auto& noted) { return noted.first == debug && noted.second == name; })) {
        return;
    }

    notedShaders.emplace_back(debug, name);
    const std::string_view shown = core::EnumNames<DebugView3D>::name(debug);
    if (!feature.empty()) {
        core::Log::info("The debug view \"{}\" leaves out the surfaces of the shader \"{}\", which declares no variant with the feature \"{}\". Add one to its \"@variants\" lines to see them there.", shown, name, feature);
    } else if (debug == DebugView3D::BaseColor) {
        core::Log::info("The debug view \"{}\" shows stripes on the surfaces of the shader \"{}\", which declares no variant without the feature \"lit\". Add one to its \"@variants\" lines to see their color there.", shown, name);
    } else {
        core::Log::info("The debug view \"{}\" shows stripes on the surfaces of the shader \"{}\", since only the standard material gives it that value. Write the value to the base color of the shader and pick the debug view \"baseColor\" to see it.", shown, name);
    }
}

// The features of the program that a surface draws its color with in a view, which the shadows and the light of the screen of the view pick beside its mesh and its material. The programs of the transmissive, the soft and the added surfaces cut by themselves, so they take no mask for the clip planes.
std::uint64_t SurfaceVariants3D::getColorBits(const ViewState3D& view, const DrawItem3D& draw, const Mesh3D& mesh, const Material3D& material, bool adds) const {
    const ViewState3D& leader = shared.views[view.leader];
    const bool transmits = view.transmits && Material3D::isTransmissive(material.getOptions());
    std::uint64_t bits = getPipelineBits(mesh, material, leader.shadows.hasTiles() || leader.keptTraits.maps, transmits) | DrawItem3D::getDrawBits(draw, mesh) | ViewState3D::getViewBits(view);
    if (!transmits && !adds && !DrawItem3D::isSoft(material)) {
        bits |= DrawItem3D::getCutBits(draw);
    }

    if ((bits & SurfaceBits3D::kLitBit) != 0 && DrawItem3D::readsScreenLight(view)) {
        bits |= SurfaceBits3D::kOcclusionBit;
    }

    const bool plain = (bits & (SurfaceBits3D::kSimpleBit | SurfaceBits3D::kDisplayBit)) != 0;
    const bool extended = material.hasShader() ? (bits & SurfaceBits3D::kLitBit) != 0 : material.hasExtensions() && (!plain || (bits & SurfaceBits3D::kMapsBit) != 0);
    if (extended) {
        bits |= SurfaceBits3D::kExtensionsBit;
    }

    if (DrawItem3D::isSoft(material)) {
        bits |= SurfaceBits3D::kSoftBit;
    }

    const bool holdsEffects = adds || (bits & SurfaceBits3D::kTransmissionBit) != 0;
    if (!holdsEffects && readsWorldEffects(view, draw, material, bits)) {
        bits |= SurfaceBits3D::kWorldEffectsBit;
    }

    if ((bits & SurfaceBits3D::kShadowBit) != 0) {
        bits |= (leader.shadows.pcss ? SurfaceBits3D::kPcssBit : 0U) | (leader.shadows.moments ? SurfaceBits3D::kMomentsBit : 0U);
        if (!holdsEffects && (bits & SurfaceBits3D::kWorldEffectsBit) == 0 && readsLampShadows(leader)) {
            bits |= SurfaceBits3D::kLampShadowsBit;
        }
    }

    return bits;
}

// A view whose lamps throw their first shadow draws without it until its programs compiled, and one whose last one left keeps the programs until the others are ready.
bool SurfaceVariants3D::readsLampShadows(const ViewState3D& leader) noexcept {
    return leader.lightTraits.lamps || leader.keptTraits.lamps;
}

std::uint64_t SurfaceVariants3D::switchWorldEffects(const ViewState3D& leader, std::uint64_t bits) noexcept {
    if ((bits & SurfaceBits3D::kWorldEffectsBit) == 0) {
        return (bits & ~SurfaceBits3D::kLampShadowsBit) | SurfaceBits3D::kWorldEffectsBit;
    }

    const bool lamps = (bits & SurfaceBits3D::kShadowBit) != 0 && readsLampShadows(leader);
    return (bits & ~SurfaceBits3D::kWorldEffectsBit) | (lamps ? SurfaceBits3D::kLampShadowsBit : 0U);
}

// The fog lies in front of every surface whose material takes it, and the other effects of the world reach the lit surfaces alone. A view that prepares draws every surface through the larger programs, and one whose effects left keeps them until the others are ready. A raw shader holds the fog in all of its programs, and the programs of the added light and of the transmissive surfaces hold every effect.
bool SurfaceVariants3D::readsWorldEffects(const ViewState3D& view, const DrawItem3D& draw, const Material3D& material, std::uint64_t bits) const {
    if (material.hasRawShader()) {
        return false;
    }

    const ViewState3D& leader = shared.views[view.leader];
    const bool every = leader.keptTraits.effects || (view.prepares && leader.lightTraits.effects);
    const bool lit = (bits & SurfaceBits3D::kLitBit) != 0;
    const bool fogged = ViewState3D::getFogKind(material.getOptions()) > 0.0F;
    return ((lit || fogged) && every) || (lit && draw.reached) || (fogged && WorldEffects3D::fogView(view));
}

} // namespace haylen::graphics3d
