#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/MaskInk3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/Substitutes3D.hpp"
#include "3d/graphics/SurfaceBits3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/DebugView3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics3d {

// Picks the variant of the program that a surface draws through, by the bits of its mesh, its material and the pass, and keeps the shaders of the surfaces of the engine and the materials that a debug view draws in their place.
class SurfaceVariants3D final {
  public:
    // The passes that a surface program draws in: the views, the G-buffer and the depth prepass, the revealage of weighted transparency, the shadow maps and the mask of outlines.
    enum class Pass : std::uint8_t {
        View,
        Additive,
        Surfaces,
        Reveal,
        Caster,
        Outline,
    };

    // The feature of the casters whose positions a compute program bent.
    static constexpr std::string_view kPreskinnedFeature = "preskinned";

    // The feature of a source whose hook moves the points it shows and writes their depth, which every draw of such a source asks for.
    static constexpr std::string_view kFragmentDepth = "fragdepth";

    explicit SurfaceVariants3D(RendererState3D& state) noexcept : shared(state) {}

    // The bits that pick the pipeline of a submesh: the variant of the program, whether back faces draw, how the mesh lays out its vertices, which attributes it has and the size of its indices.
    [[nodiscard]] static std::uint64_t getPipelineBits(const Mesh3D& mesh, const Material3D& material, bool shadowed, bool transmits) noexcept;
    [[nodiscard]] static std::uint64_t getSurfaceBits(const Mesh3D& mesh, const Material3D& material, std::uint64_t pipelineBits) noexcept;
    [[nodiscard]] static std::uint64_t getRevealBits(const Mesh3D& mesh, const Material3D& material, std::uint64_t pipelineBits) noexcept;
    [[nodiscard]] static bool readsBaseColor(std::uint64_t bits) noexcept;
    [[nodiscard]] static bool readsSurfaceTextures(std::uint64_t bits) noexcept;
    [[nodiscard]] static std::uint64_t getCasterVariant(std::uint32_t casterBits) noexcept;
    [[nodiscard]] static std::string getProgram(const graphics::Shader& shader);
    [[nodiscard]] const graphics::Shader& getSurfaceShader(const Material3D& material) const noexcept;

    // The name of the variant of the surface program of the shader for the bits of a draw in the pass. Throws the sentence that says to compile the shader again when it was compiled with another version of the shader library, the sentence that names the feature of 3D to declare when the variant needs one that the app did not declare in `graphics3d.features` of `haylen.json`, and, when the shader has no such variant, the sentence that names what the draw lacks for a surface of the engine, or the features to add to the lines of any other shader.
    [[nodiscard]] std::string getVariant(const graphics::Shader& shader, std::uint64_t bits, Pass pass) const;
    [[nodiscard]] std::optional<std::string> findNearestVariant(const graphics::Shader& shader, std::uint64_t bits, Pass pass, std::vector<std::string_view>& asked) const;
    void loadSurfaces();
    void collectSubstitutes();
    void prepareLines(const ViewState3D& view) const;
    [[nodiscard]] std::uint64_t getColorBits(const ViewState3D& view, const DrawItem3D& draw, const Mesh3D& mesh, const Material3D& material, bool adds = false) const;
    [[nodiscard]] const Material3D* findSubstitute(const ViewState3D& view, const DrawItem3D& draw, const Mesh3D& mesh, const Material3D& material);

    // The bits of the program that draws the same surface with the effects of the world where the bits hold none, and without them where they do.
    [[nodiscard]] static std::uint64_t switchWorldEffects(const ViewState3D& leader, std::uint64_t bits) noexcept;
    [[nodiscard]] bool hasVariant(const graphics::Shader& shader, std::uint64_t bits, Pass pass);
    void noteDebugShader(const ViewState3D& view, const graphics::Shader& shader, std::string_view feature);
    [[nodiscard]] static std::uint64_t getMaskBits(const ViewState3D& view, const DrawItem3D& draw, const Mesh3D& mesh, const Material3D& material, const MaskInk3D& ink) noexcept;

  private:
    // Whether a surface shader of the app has a variant with the bits for a pass, which the renderer keeps, so a frame that repeats asks no shader again.
    struct KnownVariant {
        std::weak_ptr<graphics::ShaderResource> resource;
        std::uint32_t version = 0;
        std::uint64_t bits = 0;
        Pass pass = Pass::View;
        bool draws = false;
    };

    // The feature of the extensions of a lit material.
    static constexpr std::string_view kExtensionsFeature = "extensions";

    // The attributes that the package of a surface tells of when its code reads them, also when no variant takes them, by their features and by their names for people.
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 2> kReadAttributes{{{"color", "vertex colors"}, {"tangent", "tangents"}}};

    // The features of the surface program that the bits of a draw ask for, in no order, since a variant takes the features in the order that its shader declares them.
    static constexpr std::array<std::pair<std::uint64_t, std::string_view>, 23> kFeatureBits{{{SurfaceBits3D::kDisplacedBit, "displaced"}, {SurfaceBits3D::kSimpleBit, "simple"}, {SurfaceBits3D::kDisplayBit, "display"}, {SurfaceBits3D::kSoftBit, "soft"}, {SurfaceBits3D::kProjectedBit, "projected"}, {SurfaceBits3D::kLitBit, "lit"}, {SurfaceBits3D::kExtensionsBit, kExtensionsFeature}, {SurfaceBits3D::kNormalBit, "normal"}, {SurfaceBits3D::kTangentBit, "tangent"}, {SurfaceBits3D::kMapsBit, "maps"}, {SurfaceBits3D::kTextureBit, "uv"}, {SurfaceBits3D::kColorBit, "color"}, {SurfaceBits3D::kMaskBit, "mask"}, {SurfaceBits3D::kShadowBit, "shadows"}, {SurfaceBits3D::kPcssBit, "pcss"}, {SurfaceBits3D::kMomentsBit, "moments"}, {SurfaceBits3D::kOcclusionBit, "occlusion"}, {SurfaceBits3D::kTransmissionBit, "transmission"}, {SurfaceBits3D::kMotionBit, "motion"}, {SurfaceBits3D::kLogDepthBit, "logdepth"}, {SurfaceBits3D::kSkinBit, "skin"}, {SurfaceBits3D::kMorphBit, "morph"}, {SurfaceBits3D::kStereoBit, "stereo"}}};

    // The features that only the casters ask for, whose bits mean something else in the other passes.
    static constexpr std::array<std::pair<std::uint64_t, std::string_view>, 4> kCasterBits{{{SurfaceBits3D::kTransmittanceBit, "transmittance"}, {SurfaceBits3D::kCausticsBit, "caustics"}, {SurfaceBits3D::kPreskinnedBit, kPreskinnedFeature}, {SurfaceBits3D::kDepthMomentsBit, "depthmoments"}}};

    // The feature of the programs that hold the fog, the decals, the probes and the lights that need more than the plain ones, which the passes that show the color of a surface ask for.
    static constexpr std::string_view kWorldEffectsFeature = "worldeffects";

    // The feature of the programs without the effects of the world that read the shadows of the point and spot lights, which a surface shader without it leaves to its programs with those effects.
    static constexpr std::string_view kLampShadowsFeature = "lampshadows";

    // The feature of a source whose coverage hook cuts its points, which every draw asks for, of a mask, and of a source whose light hook reflects each light, which its lit draws ask for.
    static constexpr std::string_view kCoverageFeature = "coverage";
    static constexpr std::string_view kMaskFeature = "mask";
    static constexpr std::string_view kLightingFeature = "lighting";

    [[nodiscard]] static bool readsLampShadows(const ViewState3D& leader) noexcept;
    [[nodiscard]] bool readsWorldEffects(const ViewState3D& view, const DrawItem3D& draw, const Material3D& material, std::uint64_t bits) const;
    [[nodiscard]] static std::uint64_t getPlainBits(const Mesh3D& mesh, const Material3D& material, bool shadowed) noexcept;
    [[nodiscard]] static std::uint64_t getMeshBits(const Mesh3D& mesh, const Material3D::Options& options) noexcept;
    [[nodiscard]] std::optional<std::string> findVariant(const graphics::Shader& shader, std::uint64_t bits, Pass pass, std::vector<std::string_view>& asked) const;
    void checkLibrary(const graphics::Shader& shader, std::string_view variant) const;
    void checkTakenFeatures(const graphics::Shader& shader, const std::vector<std::string_view>& asked) const;

    RendererState3D& shared;
    std::optional<graphics::Shader> meshShader;

    // The standard surface, the surface shaders of the engine that the app carries and the package of the blocks of the library that none of them reads, whose bindings of the shader library every surface shader that the renderer draws declares alike.
    std::vector<graphics::Shader> librarySurfaces;

    // The surface of the contours of materials, which `Material3D::prepareContour` takes.
    std::optional<graphics::Shader> contourShader;

    // The surface of the wireframes of materials, which `Material3D::prepareWireframe` takes.
    std::optional<graphics::Shader> wireShader;

    // The materials that a debug view draws in the place of others, the variants of the shaders of the app that they asked for, and the shaders whose surfaces the log told that a debug view cannot show.
    Substitutes3D substitutes;
    std::vector<KnownVariant> knownVariants;
    std::vector<std::pair<DebugView3D, std::string>> notedShaders;
};

} // namespace haylen::graphics3d
