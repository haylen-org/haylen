#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"

namespace haylen::graphics3d {

// The features of 3D that an app draws with, which `graphics3d.features` of `haylen.json` declares, so the app carries only the variants of the shaders of 3D that they need. An app without the key keeps every feature, and an empty list keeps no 3D at all. The tooling strips the shader packages of an app by these features and the renderer refuses a draw that needs a feature the app did not declare, with the sentence that names it, in every configuration alike.
class Features3D final {
  public:
    static constexpr std::array<std::string_view, 24> kFeatures{"alphaMask", "contours", "displayModels", "lampShadows", "logarithmicDepth", "materialDisplacement", "materialExtensions", "materialTextures", "morphTargets", "outlines", "pathTracing", "readyMaterials", "screenEffects", "shadows", "simpleModels", "skinning", "softShadows", "stereoViews", "transmission", "transparentViews", "vertexColors", "weightedTransparency", "wireframes", "worldEffects"};

    // The feature of the surfaces that leave out points, which the change between two levels of detail draws through too.
    static constexpr std::string_view kAlphaMask = "alphaMask";

    // The feature of the contours of materials, whose normals the meshes of an app that leaves it out never make.
    static constexpr std::string_view kContours = "contours";

    // The feature of the morph targets of meshes, whose variants the motion of a mesh with the option `motion` draws through too.
    static constexpr std::string_view kMorphTargets = "morphTargets";

    // The feature of the wireframes of materials, whose barycentric coordinates the meshes of an app that leaves it out never keep on the GPU.
    static constexpr std::string_view kWireframes = "wireframes";

    // A feature of the shaders of 3D with the features of an app that keep it, any one of them, such as the G-buffer, which the effects of the screen and the transmissive surfaces both read. The features of shaders that no row names, such as `lit`, `normal` and `uv`, belong to every app that draws in 3D.
    struct ShaderFeature {
        std::string_view name;
        std::array<std::string_view, 2> keptBy{};
    };

    static constexpr std::array<ShaderFeature, 32> kShaderFeatures{{
        {"additive", {"transparentViews"}}, {"barycentric", {"wireframes"}}, {"caster", {"shadows"}}, {"caustics", {"transmission"}}, {"color", {"vertexColors"}}, {"depthmoments", {"softShadows"}}, {"displaced", {"materialDisplacement"}}, {"display", {"displayModels"}}, {"extensions", {"materialExtensions"}}, {"gbuffer", {"screenEffects", "transmission"}}, {"lampshadows", {"lampShadows"}}, {"layer", {"stereoViews"}}, {"logdepth", {"logarithmicDepth"}}, {"maps", {"materialTextures"}}, {"mask", {"alphaMask"}}, {"moments", {"softShadows"}}, {"morph", {"morphTargets"}}, {"motion", {"screenEffects"}}, {"occlusion", {"screenEffects"}}, {"outline", {"outlines"}}, {"pcss", {"softShadows"}}, {"preskinned", {"morphTargets", "skinning"}}, {"projected", {"materialExtensions"}}, {"reveal", {"weightedTransparency"}}, {"shadows", {"shadows"}}, {"simple", {"simpleModels"}}, {"skin", {"skinning"}}, {"stereo", {"stereoViews"}}, {"tangent", {"materialTextures", "materialExtensions"}}, {"transmission", {"transmission"}}, {"transmittance", {"shadows"}}, {"worldeffects", {"worldEffects"}},
    }};

    // A shader package of 3D, which the folder `haylen-shaders` of a package holds, with the features of an app that the whole package needs, none for a package that every app that draws in 3D carries, such as the trail, whose every variant reads the tangents and the colors of its strip.
    struct Package {
        std::string_view name;
        std::array<std::string_view, 2> needs{};
    };

    static constexpr std::array<Package, 100> kPackages{{{"afterimage3d", {}}, {"anchor3d", {"screenEffects"}}, {"ascii3d", {}}, {"atmosphere3d", {}}, {"bend3d", {}}, {"bloom3d", {}}, {"blur3d", {}}, {"camera3d", {}}, {"cloth3d", {}}, {"clouds3d", {}}, {"cloudvolumes3d", {"screenEffects"}}, {"clusters3d", {}}, {"colorlook3d", {}}, {"colorvision3d", {}}, {"contact3d", {"screenEffects"}}, {"contour3d", {"contours"}}, {"crt3d", {}}, {"culling3d", {}}, {"debug3d", {}}, {"decals3d", {}}, {"denoise3d", {"screenEffects"}}, {"edgelines3d", {"screenEffects"}}, {"effects3d", {"readyMaterials"}}, {"energy3d", {"readyMaterials"}}, {"environment3d", {}}, {"exposure3d", {}}, {"eyelight3d", {}}, {"eyedome3d", {"screenEffects"}}, {"flare3d", {}}, {"flash3d", {}}, {"fluid3d", {}}, {"foggrid3d", {}}, {"foliage3d", {}}, {"fur3d", {"alphaMask"}}, {"fxaa3d", {}}, {"glitch3d", {}}, {"halftone3d", {}}, {"history3d", {}}, {"impostor3d", {}}, {"impostorbake3d", {"screenEffects"}}, {"inspect3d", {}}, {"lens3d", {}}, {"lightmapbake3d", {"pathTracing"}}, {"lightprobes3d", {}}, {"line3d", {"materialTextures", "vertexColors"}}, {"mask3d", {}}, {"mesh3d", {}}, {"metaballs3d", {}}, {"mirror3d", {}}, {"occlusion3d", {"screenEffects"}}, {"octahedral3d", {}}, {"outline3d", {"outlines", "screenEffects"}}, {"particle3d", {}}, {"particles3d", {}}, {"pathtrace3d", {"pathTracing"}}, {"pixelation3d", {"screenEffects"}}, {"point3d", {"vertexColors"}}, {"pointcloud3d", {"vertexColors"}}, {"posterize3d", {}}, {"present3d", {}}, {"preskin3d", {"shadows"}}, {"probe3d", {}}, {"reflection3d", {"screenEffects"}}, {"resolve3d", {}}, {"retro3d", {"readyMaterials"}}, {"scale3d", {}}, {"scenedepth3d", {"screenEffects"}}, {"screenshadows3d", {"shadows", "screenEffects"}}, {"shadingrate3d", {}}, {"shadowtiles3d", {}}, {"shafts3d", {}}, {"sky3d", {}}, {"skymotion3d", {}}, {"smaa3d", {}}, {"splat3d", {}}, {"splatsort3d", {}}, {"sprite3d", {}}, {"taa3d", {}}, {"terrain3d", {}}, {"text3d", {"vertexColors"}}, {"tone3d-aces", {}}, {"tone3d-agx", {}}, {"tone3d-cineon", {}}, {"tone3d-neutral", {}}, {"tone3d-none", {}}, {"tone3d-reinhard", {}}, {"tracetextures3d", {}}, {"trail3d", {"materialTextures", "vertexColors"}}, {"transition3d", {}}, {"underwater3d", {}}, {"values3d", {}}, {"vertexanimation3d", {}}, {"volume3d", {"screenEffects"}}, {"voxels3d", {"screenEffects"}}, {"water3d", {}}, {"watercaustics3d", {}}, {"waterwake3d", {}}, {"waterwaves3d", {}}, {"weighted3d", {"weightedTransparency"}}, {"wire3d", {"wireframes"}}}};

    // The features of an app without the key, which keeps every feature.
    Features3D() noexcept;

    // Reads the key `features` of the `graphics3d` section of `haylen.json`, whose other keys `RenderSettings3D` reads. Throws `std::invalid_argument` with the key as `haylen.json` writes it for a value that is no list of the names of `kFeatures`, or a name given twice.
    [[nodiscard]] static Features3D readSection(const core::Json& section);

    // The features that a list names, such as the `features` of a material graph. Throws `std::invalid_argument` for a name that is not in `kFeatures`, or a name given twice, with the sentence that starts with the place of the list.
    [[nodiscard]] static Features3D of(std::span<const std::string_view> names, std::string_view place);

    // The features that an app keeps once it draws with the shader packages of the app around it, those that both apps keep, while a feature that the app itself keeps and the other one leaves out names the other app in the sentence of its draw. An app whose list is empty draws no 3D with any packages.
    [[nodiscard]] Features3D borrowingFrom(const Features3D& other, std::string_view otherApp) const;

    [[nodiscard]] bool has(std::string_view feature) const noexcept;

    // Whether the app declared the key, which keeps the features it lists.
    [[nodiscard]] bool isDeclared() const noexcept {
        return declared;
    }

    // Whether the app draws in 3D at all, which an empty list turns off.
    [[nodiscard]] bool hasAny() const noexcept {
        return !declared || kept != 0 || !host.empty();
    }

    // The first feature of the app that the features of a variant need and the app lacks, the first that would keep it where several would, or nothing when the app keeps the variant.
    [[nodiscard]] std::optional<std::string_view> findMissing(std::span<const std::string_view> shaderFeatures) const noexcept;

    // The first feature that the features of a variant need and the list of a material graph lacks, by the name that the app lists where several would keep it, or nothing when the list keeps the variant.
    [[nodiscard]] std::optional<std::string_view> findMissing(std::span<const std::string_view> shaderFeatures, const Features3D& app) const noexcept;

    // The features of the shaders of 3D that the app lacks, in the order of `kShaderFeatures`, none for an app without the key, whose variants the compiler of the surface and raw shaders of the app leaves out.
    [[nodiscard]] std::vector<std::string_view> getLeftOutShaderFeatures() const;

    // The feature of the app that a shader package of 3D needs and the app lacks, or nothing when the app carries the package. Throws `std::invalid_argument` for a name that is no package of 3D.
    [[nodiscard]] std::optional<std::string_view> findMissingPackage(std::string_view package) const;

    // The sentence that a draw which needs a feature the app lacks fails with, which names the key to add and the surface shader or the material graph of the draw, if it has one of its own.
    [[nodiscard]] std::string describeMissing(std::string_view feature, std::string_view shader = {}) const;

    // The same sentence for what needs the feature, such as `The draw`, with another way out besides the key, such as `pick the filter "pcf"`.
    [[nodiscard]] std::string describeMissingFor(std::string_view user, std::string_view feature, std::string_view otherWay) const;

    // The sentence that a draw fails with when the material graph of its shader, named by its file, leaves out the feature, alone or along with the app.
    [[nodiscard]] std::string describeMissingInGraph(std::string_view feature, std::string_view graph) const;

  private:
    [[nodiscard]] static std::optional<std::size_t> find(std::string_view feature) noexcept;
    [[nodiscard]] static std::string listNames();

    // Whether the app keeps the feature and the app whose shader packages it draws with leaves it out.
    [[nodiscard]] bool isLeftOutByHost(std::string_view feature) const noexcept;
    [[nodiscard]] bool keeps(const ShaderFeature& feature) const noexcept;

    bool declared = false;
    std::uint32_t kept = 0;

    // The name of the app whose shader packages this one draws with, and the features that this app keeps and that one leaves out.
    std::string host;
    std::uint32_t leftOutByHost = 0;
};

} // namespace haylen::graphics3d
