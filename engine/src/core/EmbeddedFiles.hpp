#pragma once

#include <cstdint>
#include <span>

namespace haylen::core {

// Files compiled into the engine, so it can draw text before any package loads. The build generates the method bodies.
class EmbeddedFiles final {
  public:
    // Roboto Medium, under the Apache License 2.0 that `engine/fonts/roboto-license.txt` holds, which draws the text of the default font.
    [[nodiscard]] static std::span<const std::uint8_t> getDefaultFont();

    // Space Mono Regular, under the SIL Open Font License 1.1 that `engine/fonts/space-mono-license.txt` holds, which draws the monospace text of the UI.
    [[nodiscard]] static std::span<const std::uint8_t> getMonospaceFont();

    // The Thai phrase model of BudouX, a JSON file under the Apache 2.0 license.
    [[nodiscard]] static std::span<const std::uint8_t> getThaiPhraseModel();

    // The shader packages of the programs of the 2D renderer, which the Haylen shader compiler writes when the engine builds.
    [[nodiscard]] static std::span<const std::uint8_t> getSpriteShader();
    [[nodiscard]] static std::span<const std::uint8_t> getTextShader();
    [[nodiscard]] static std::span<const std::uint8_t> getMeshShader();
    [[nodiscard]] static std::span<const std::uint8_t> getBlendShader();
    [[nodiscard]] static std::span<const std::uint8_t> getCompositeShader();
    [[nodiscard]] static std::span<const std::uint8_t> getFilterShader();
    [[nodiscard]] static std::span<const std::uint8_t> getLightShader();
    [[nodiscard]] static std::span<const std::uint8_t> getMetaballShader();
    [[nodiscard]] static std::span<const std::uint8_t> getFieldShader();
    [[nodiscard]] static std::span<const std::uint8_t> getProgressiveShader();
    [[nodiscard]] static std::span<const std::uint8_t> getRecolorShader();
    [[nodiscard]] static std::span<const std::uint8_t> getEffectShader();
    [[nodiscard]] static std::span<const std::uint8_t> getShapeShader();
    [[nodiscard]] static std::span<const std::uint8_t> getBoxShader();
    [[nodiscard]] static std::span<const std::uint8_t> getBackdropShader();
    [[nodiscard]] static std::span<const std::uint8_t> getGlassShader();

    // The shader package of the compute programs that simulate the particles of 2D on the GPU.
    [[nodiscard]] static std::span<const std::uint8_t> getParticles2DShader();

    // The shader package of the program that converts the frames of streams into images of the engine, which every renderer samples.
    [[nodiscard]] static std::span<const std::uint8_t> getStreamShader();
    [[nodiscard]] static std::span<const std::uint8_t> getTexelsShader();
    [[nodiscard]] static std::span<const std::uint8_t> getAlgorithmsShader();

    // The shader packages of the programs of 3D: the meshes, their shadows, the output of a view onto its destination through each tone mapping of the engine, the resolve of the samples of a view by their weights, the ambient occlusion of a view and its automatic exposure.
    [[nodiscard]] static std::span<const std::uint8_t> getMesh3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getShadow3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getReveal3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getWeighted3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getAgxTone3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getAcesTone3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getReinhardTone3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getCineonTone3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getNeutralTone3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getNoneTone3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getResolve3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getOcclusion3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getDenoise3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getContact3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getReflection3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getHistory3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getSky3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getTaa3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getFxaa3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getSmaa3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getScale3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getBloom3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getFlare3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getShafts3DShader();
    [[nodiscard]] static std::span<const std::uint8_t> getExposure3DShader();

    // The table of the linearly transformed cosines of the reflection of GGX that rectangle lights read, which `haylen_art.ltc_tables` fits.
    [[nodiscard]] static std::span<const std::uint8_t> getLtcTable();

    // The forms of numbers, dates and lists of the locales of the CLDR, which the library `haylen-cldr` embeds.
    [[nodiscard]] static std::span<const std::uint8_t> getCldrLocales();

    // The highlight rules of Lua, JSON and the Haylen shader language, which `text::HighlightRules::getBuiltIn` reads.
    [[nodiscard]] static std::span<const std::uint8_t> getLuaHighlightRules();
    [[nodiscard]] static std::span<const std::uint8_t> getJsonHighlightRules();
    [[nodiscard]] static std::span<const std::uint8_t> getShaderHighlightRules();

    // The shader packages of the conformance tests of the GPU devices, of the terms of the reflection of the shader library of 3D, of the material of the image tests that reads its texture at scattered points, of the material of glass that reads what lies behind it shifted, of the material that shows the depth of a render target as gray, of the tone mapping of the image tests of 3D, of the surface of those tests that moves its vertices and cuts itself by a texture, of the surface that shades and cuts itself through the hooks of the surface contract, of the surface that shows what those hooks read of the scene behind it, of the sphere that a surface and a raw shader march to, of the surface whose gray follows the time of the world, of the surface whose roughness the nodes of a material graph compute, of the surface that the model tool makes of the procedural graph of a wall, of the raw shader that reads its uniforms and texture of the post material that tints and stripes the image and of the post material that adds the bright light of a smaller image where the surfaces face the camera, the glTF files of the grid of materials and of the textured cube of the reference cases of 3D and of that wall and the textures of Basis Universal in ETC1S and in UASTC, which only `haylen-gpu-tests` embeds.
    [[nodiscard]] static std::span<const std::uint8_t> getConformanceShader();
    [[nodiscard]] static std::span<const std::uint8_t> getBrdfTermsShader();
    [[nodiscard]] static std::span<const std::uint8_t> getScatteredSamplingShader();
    [[nodiscard]] static std::span<const std::uint8_t> getBackdropShiftShader();
    [[nodiscard]] static std::span<const std::uint8_t> getTargetDepthShader();
    [[nodiscard]] static std::span<const std::uint8_t> getSoftToneShader();
    [[nodiscard]] static std::span<const std::uint8_t> getPushedSurfaceShader();
    [[nodiscard]] static std::span<const std::uint8_t> getHookedSurfaceShader();
    [[nodiscard]] static std::span<const std::uint8_t> getParametersSurfaceShader();
    [[nodiscard]] static std::span<const std::uint8_t> getAttributesSurfaceShader();
    [[nodiscard]] static std::span<const std::uint8_t> getSceneSurfaceShader();
    [[nodiscard]] static std::span<const std::uint8_t> getMarchedSphereShader();
    [[nodiscard]] static std::span<const std::uint8_t> getTimedSurfaceShader();
    [[nodiscard]] static std::span<const std::uint8_t> getGraphSurfaceShader();
    [[nodiscard]] static std::span<const std::uint8_t> getProceduralWallShader();
    [[nodiscard]] static std::span<const std::uint8_t> getRawSphereShader();
    [[nodiscard]] static std::span<const std::uint8_t> getRawPatternShader();
    [[nodiscard]] static std::span<const std::uint8_t> getRawStatesShader();
    [[nodiscard]] static std::span<const std::uint8_t> getSimulationShader();
    [[nodiscard]] static std::span<const std::uint8_t> getPostScanlinesShader();
    [[nodiscard]] static std::span<const std::uint8_t> getAntialiasingGatherShader();
    [[nodiscard]] static std::span<const std::uint8_t> getEffectCornersShader();
    [[nodiscard]] static std::span<const std::uint8_t> getPostGlowShader();
    [[nodiscard]] static std::span<const std::uint8_t> getPostParametersShader();
    [[nodiscard]] static std::span<const std::uint8_t> getMaterialGridModel();
    [[nodiscard]] static std::span<const std::uint8_t> getTexturedMaterialsModel();
    [[nodiscard]] static std::span<const std::uint8_t> getProceduralWallModel();
    [[nodiscard]] static std::span<const std::uint8_t> getBasisOpaqueTexture();
    [[nodiscard]] static std::span<const std::uint8_t> getBasisAlphaTexture();
};

} // namespace haylen::core
