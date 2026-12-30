#include "2d/graphics/RendererState2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "2d/graphics/EdgeColor2D.hpp"
#include "2d/graphics/FrameStorage2D.hpp"
#include "2d/graphics/MaterialResource2D.hpp"
#include "core/EmbeddedFiles.hpp"
#include "gpu/ImageInfo.hpp"
#include "haylen/2d/lighting/Light2D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "math/HalfFloat.hpp"

namespace haylen::graphics2d {

debug::ObjectCounter& RendererState2D::bufferCounter = *new debug::ObjectCounter("RendererBuffers", debug::ObjectCounter::Kind::Native);

std::uint64_t RendererState2D::submissions = 0;

const std::array<std::span<const std::uint8_t> (*)(), 16> RendererState2D::kPackages{&core::EmbeddedFiles::getSpriteShader, &core::EmbeddedFiles::getTextShader, &core::EmbeddedFiles::getMeshShader, &core::EmbeddedFiles::getBlendShader, &core::EmbeddedFiles::getCompositeShader, &core::EmbeddedFiles::getLightShader, &core::EmbeddedFiles::getMetaballShader, &core::EmbeddedFiles::getRecolorShader, &core::EmbeddedFiles::getEffectShader, &core::EmbeddedFiles::getShapeShader, &core::EmbeddedFiles::getBackdropShader, &core::EmbeddedFiles::getGlassShader, &core::EmbeddedFiles::getFilterShader, &core::EmbeddedFiles::getBoxShader, &core::EmbeddedFiles::getFieldShader, &core::EmbeddedFiles::getProgressiveShader};

// clang-format off
const std::array<RendererState2D::ProgramSource, RendererState2D::kProgramCount> RendererState2D::kPrograms{{
    {.package = 0, .program = "sprite", .lit = "sprite_lit", .litColors = "sprite_litcolors"},
    {.package = 1, .program = "text", .lit = "text_lit", .litColors = "text_litcolors"},
    {.package = 2, .program = "mesh", .lit = "mesh_lit", .litColors = "mesh_litcolors"},
    {.package = 3, .program = "blend", .lit = "blend_lit", .litColors = "blend_litcolors"},
    {.package = 4, .program = "composite", .lit = "", .litColors = ""},
    {.package = 5, .program = "light", .lit = "", .litColors = ""},
    {.package = 6, .program = "metaball", .lit = "metaball_lit", .litColors = "metaball_litcolors"},
    {.package = 7, .program = "recolor", .lit = "recolor_lit", .litColors = "recolor_litcolors"},
    {.package = 12, .program = "filter", .lit = "", .litColors = ""},
    {.package = 8, .program = "effect", .lit = "effect_lit", .litColors = "effect_litcolors"},
    {.package = 9, .program = "shape", .lit = "shape_lit", .litColors = "shape_litcolors"},
    {.package = 0, .program = "sprite_batch8", .lit = "sprite_batch8_lit", .litColors = "sprite_batch8_litcolors"},
    {.package = 10, .program = "backdrop", .lit = "", .litColors = ""},
    {.package = 1, .program = "text_gradient", .lit = "text_gradient_lit", .litColors = "text_gradient_litcolors"},
    {.package = 11, .program = "glass", .lit = "", .litColors = ""},
    {.package = 4, .program = "composite_lighting", .lit = "", .litColors = ""},
    {.package = 5, .program = "light_shadowed", .lit = "", .litColors = ""},
    {.package = 5, .program = "light_uniform", .lit = "", .litColors = ""},
    {.package = 5, .program = "light_uniform_shadowed", .lit = "", .litColors = ""},
    {.package = 1, .program = "text_plain", .lit = "text_plain_lit", .litColors = "text_plain_litcolors"},
    {.package = 13, .program = "box", .lit = "box_lit", .litColors = "box_litcolors"},
    {.package = 13, .program = "box_shadow", .lit = "box_shadow_lit", .litColors = "box_shadow_litcolors"},
    {.package = 14, .program = "field", .lit = "field_lit", .litColors = "field_litcolors"},
    {.package = 14, .program = "field_shadowed", .lit = "field_shadowed_lit", .litColors = "field_shadowed_litcolors"},
    {.package = 15, .program = "progressive", .lit = "", .litColors = ""},
    {.package = 15, .program = "progressive_mapped", .lit = "", .litColors = ""},
}};

const std::array<std::string_view, 48> RendererState2D::kBoxVariants{
    "box", "box_shape", "box_sides", "box_shape_sides", "box_dashed", "box_shape_dashed", "box_sides_dashed", "box_shape_sides_dashed",
    "box_gradient", "box_shape_gradient", "box_sides_gradient", "box_shape_sides_gradient", "box_dashed_gradient", "box_shape_dashed_gradient", "box_sides_dashed_gradient", "box_shape_sides_dashed_gradient",
    "box_lit", "box_shape_lit", "box_sides_lit", "box_shape_sides_lit", "box_dashed_lit", "box_shape_dashed_lit", "box_sides_dashed_lit", "box_shape_sides_dashed_lit",
    "box_gradient_lit", "box_shape_gradient_lit", "box_sides_gradient_lit", "box_shape_sides_gradient_lit", "box_dashed_gradient_lit", "box_shape_dashed_gradient_lit", "box_sides_dashed_gradient_lit", "box_shape_sides_dashed_gradient_lit",
    "box_litcolors", "box_shape_litcolors", "box_sides_litcolors", "box_shape_sides_litcolors", "box_dashed_litcolors", "box_shape_dashed_litcolors", "box_sides_dashed_litcolors", "box_shape_sides_dashed_litcolors",
    "box_gradient_litcolors", "box_shape_gradient_litcolors", "box_sides_gradient_litcolors", "box_shape_sides_gradient_litcolors", "box_dashed_gradient_litcolors", "box_shape_dashed_gradient_litcolors", "box_sides_dashed_gradient_litcolors", "box_shape_sides_dashed_gradient_litcolors",
};

const std::array<std::string_view, 6> RendererState2D::kBoxShadowVariants{"box_shadow", "box_shape_shadow", "box_shadow_lit", "box_shape_shadow_lit", "box_shadow_litcolors", "box_shape_shadow_litcolors"};
const std::array<std::string_view, 9> RendererState2D::kBatchVariants{"sprite_batch8", "sprite_batch4", "sprite_batch2", "sprite_batch8_lit", "sprite_batch4_lit", "sprite_batch2_lit", "sprite_batch8_litcolors", "sprite_batch4_litcolors", "sprite_batch2_litcolors"};
const std::array<std::string_view, 3> RendererState2D::kFilteredBlendVariants{"blend_filtered", "blend_filtered_lit", "blend_filtered_litcolors"};

const std::array<std::array<std::string_view, 2>, 3> RendererState2D::kFastVariants{{{"sprite_direct", "sprite_solid"}, {"mesh_direct", "mesh_solid"}, {"shape_direct", "shape_solid"}}};

const std::array<RendererState2D::CompositeVariant, 25> RendererState2D::kCompositeVariants{{
    {0, "composite", "composite_lighting"},
    {kEffectsFeature, "composite_effects", "composite_lighting_effects"},
    {kLookupFeature, "composite_lookup", "composite_lighting_lookup"},
    {kEffectsFeature | kLookupFeature, "composite_effects_lookup", "composite_lighting_effects_lookup"},
    {kTonesFeature, "composite_tones", "composite_lighting_tones"},
    {kEffectsFeature | kTonesFeature, "composite_effects_tones", "composite_lighting_effects_tones"},
    {kLookupFeature | kTonesFeature, "composite_lookup_tones", "composite_lighting_lookup_tones"},
    {kEffectsFeature | kLookupFeature | kTonesFeature, "composite_effects_lookup_tones", "composite_lighting_effects_lookup_tones"},
    {kFirstFeature, "composite_first", "composite_lighting_first"},
    {kFirstFeature | kEffectsFeature, "composite_effects_first", "composite_lighting_effects_first"},
    {kFinishFeature, "composite_finish", ""},
    {kFinishFeature | kLookupFeature, "composite_finish_lookup", ""},
    {kFinishFeature | kTonesFeature, "composite_finish_tones", ""},
    {kFinishFeature | kLookupFeature | kTonesFeature, "composite_finish_lookup_tones", ""},
    {kFinishFeature | kTonesFeature * 2, "composite_finish_tones_agx", ""},
    {kFinishFeature | kLookupFeature | kTonesFeature * 2, "composite_finish_lookup_tones_agx", ""},
    {kFinishFeature | kTonesFeature * 3, "composite_finish_tones_aces", ""},
    {kFinishFeature | kLookupFeature | kTonesFeature * 3, "composite_finish_lookup_tones_aces", ""},
    {kFinishFeature | kTonesFeature * 4, "composite_finish_tones_reinhard", ""},
    {kFinishFeature | kLookupFeature | kTonesFeature * 4, "composite_finish_lookup_tones_reinhard", ""},
    {kFinishFeature | kTonesFeature * 5, "composite_finish_tones_cineon", ""},
    {kFinishFeature | kLookupFeature | kTonesFeature * 5, "composite_finish_lookup_tones_cineon", ""},
    {kFinishFeature | kTonesFeature * 6, "composite_finish_tones_neutral", ""},
    {kFinishFeature | kLookupFeature | kTonesFeature * 6, "composite_finish_lookup_tones_neutral", ""},
    {kPlainFeature, "composite_plain", "composite_lighting_plain"},
}};
// clang-format on

// The vertex layouts below read these records at fixed offsets.
static_assert(sizeof(GpuInstance2D) == 48 && sizeof(GpuVertex2D) == 20 && sizeof(LightInstance2D) == 144);

const std::array<RendererState2D::Input, 9> RendererState2D::kSpriteInputs{{
    {.name = "corner", .buffer = 0, .offset = 0, .format = gpu::Device::VertexFormat::Float2},
    {.name = "instance_position", .buffer = 1, .offset = 0, .format = gpu::Device::VertexFormat::Float2},
    {.name = "instance_size", .buffer = 1, .offset = 8, .format = gpu::Device::VertexFormat::Float2},
    {.name = "instance_uv", .buffer = 1, .offset = 16, .format = gpu::Device::VertexFormat::UShort4Normalized},
    {.name = "instance_color", .buffer = 1, .offset = 24, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "instance_flash", .buffer = 1, .offset = 28, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "instance_rotation", .buffer = 1, .offset = 32, .format = gpu::Device::VertexFormat::Float},
    {.name = "instance_parameters", .buffer = 1, .offset = 36, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "instance_pivot", .buffer = 1, .offset = 40, .format = gpu::Device::VertexFormat::Float2},
}};

const std::array<RendererState2D::Input, 11> RendererState2D::kBatchInputs{{
    {.name = "corner", .buffer = 0, .offset = 0, .format = gpu::Device::VertexFormat::Float2},
    {.name = "instance_position", .buffer = 1, .offset = 0, .format = gpu::Device::VertexFormat::Float2},
    {.name = "instance_size", .buffer = 1, .offset = 8, .format = gpu::Device::VertexFormat::Float2},
    {.name = "instance_uv", .buffer = 1, .offset = 16, .format = gpu::Device::VertexFormat::UShort4Normalized},
    {.name = "instance_color", .buffer = 1, .offset = 24, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "instance_flash", .buffer = 1, .offset = 28, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "instance_rotation", .buffer = 1, .offset = 32, .format = gpu::Device::VertexFormat::Float},
    {.name = "instance_parameters", .buffer = 1, .offset = 36, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "instance_pivot", .buffer = 1, .offset = 40, .format = gpu::Device::VertexFormat::Float2},
    {.name = "instance_data", .buffer = 2, .offset = 0, .format = gpu::Device::VertexFormat::Float4},
    {.name = "instance_texture", .buffer = 2, .offset = 16, .format = gpu::Device::VertexFormat::Float},
}};

const std::array<RendererState2D::Input, 13> RendererState2D::kRecolorInputs{{
    {.name = "corner", .buffer = 0, .offset = 0, .format = gpu::Device::VertexFormat::Float2},
    {.name = "instance_position", .buffer = 1, .offset = 0, .format = gpu::Device::VertexFormat::Float2},
    {.name = "instance_size", .buffer = 1, .offset = 8, .format = gpu::Device::VertexFormat::Float2},
    {.name = "instance_uv", .buffer = 1, .offset = 16, .format = gpu::Device::VertexFormat::UShort4Normalized},
    {.name = "instance_color", .buffer = 1, .offset = 24, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "instance_flash", .buffer = 1, .offset = 28, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "instance_rotation", .buffer = 1, .offset = 32, .format = gpu::Device::VertexFormat::Float},
    {.name = "instance_parameters", .buffer = 1, .offset = 36, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "instance_pivot", .buffer = 1, .offset = 40, .format = gpu::Device::VertexFormat::Float2},
    {.name = "instance_red", .buffer = 2, .offset = 0, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "instance_green", .buffer = 2, .offset = 4, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "instance_blue", .buffer = 2, .offset = 8, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "instance_yellow", .buffer = 2, .offset = 12, .format = gpu::Device::VertexFormat::UByte4Normalized},
}};

const std::array<RendererState2D::Input, 15> RendererState2D::kEffectInputs{{
    {.name = "corner", .buffer = 0, .offset = 0, .format = gpu::Device::VertexFormat::Float2},
    {.name = "instance_position", .buffer = 1, .offset = 0, .format = gpu::Device::VertexFormat::Float2},
    {.name = "instance_size", .buffer = 1, .offset = 8, .format = gpu::Device::VertexFormat::Float2},
    {.name = "instance_uv", .buffer = 1, .offset = 16, .format = gpu::Device::VertexFormat::UShort4Normalized},
    {.name = "instance_color", .buffer = 1, .offset = 24, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "instance_flash", .buffer = 1, .offset = 28, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "instance_rotation", .buffer = 1, .offset = 32, .format = gpu::Device::VertexFormat::Float},
    {.name = "instance_parameters", .buffer = 1, .offset = 36, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "instance_pivot", .buffer = 1, .offset = 40, .format = gpu::Device::VertexFormat::Float2},
    {.name = "effect_dissolve_color", .buffer = 2, .offset = 0, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "effect_outline_color", .buffer = 2, .offset = 4, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "effect_glow_color", .buffer = 2, .offset = 8, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "effect_amounts", .buffer = 2, .offset = 12, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "effect_reach", .buffer = 2, .offset = 16, .format = gpu::Device::VertexFormat::Float2},
    {.name = "effect_widths", .buffer = 2, .offset = 24, .format = gpu::Device::VertexFormat::Float2},
}};

const std::array<RendererState2D::Input, 15> RendererState2D::kGradientTextInputs{{
    {.name = "corner", .buffer = 0, .offset = 0, .format = gpu::Device::VertexFormat::Float2},
    {.name = "instance_position", .buffer = 1, .offset = 0, .format = gpu::Device::VertexFormat::Float2},
    {.name = "instance_size", .buffer = 1, .offset = 8, .format = gpu::Device::VertexFormat::Float2},
    {.name = "instance_uv", .buffer = 1, .offset = 16, .format = gpu::Device::VertexFormat::UShort4Normalized},
    {.name = "instance_color", .buffer = 1, .offset = 24, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "instance_flash", .buffer = 1, .offset = 28, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "instance_rotation", .buffer = 1, .offset = 32, .format = gpu::Device::VertexFormat::Float},
    {.name = "instance_parameters", .buffer = 1, .offset = 36, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "instance_pivot", .buffer = 1, .offset = 40, .format = gpu::Device::VertexFormat::Float2},
    {.name = "gradient_line", .buffer = 2, .offset = 0, .format = gpu::Device::VertexFormat::Float3},
    {.name = "gradient_color_0", .buffer = 2, .offset = 12, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "gradient_color_1", .buffer = 2, .offset = 16, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "gradient_color_2", .buffer = 2, .offset = 20, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "gradient_color_3", .buffer = 2, .offset = 24, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "gradient_offsets", .buffer = 2, .offset = 28, .format = gpu::Device::VertexFormat::UShort4Normalized},
}};

const std::array<RendererState2D::Input, 9> RendererState2D::kShapeInputs{{
    {.name = "corner", .buffer = 0, .offset = 0, .format = gpu::Device::VertexFormat::Float2},
    {.name = "shape_center", .buffer = 1, .offset = 0, .format = gpu::Device::VertexFormat::Float2},
    {.name = "shape_half_size", .buffer = 1, .offset = 8, .format = gpu::Device::VertexFormat::Float2},
    {.name = "shape_rotation", .buffer = 1, .offset = 16, .format = gpu::Device::VertexFormat::Float},
    {.name = "shape_reach", .buffer = 1, .offset = 20, .format = gpu::Device::VertexFormat::Half2},
    {.name = "shape_color", .buffer = 1, .offset = 24, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "shape_border_color", .buffer = 1, .offset = 28, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "shape_form", .buffer = 1, .offset = 32, .format = gpu::Device::VertexFormat::UShort4Normalized},
    {.name = "shape_radii", .buffer = 1, .offset = 40, .format = gpu::Device::VertexFormat::UShort4Normalized},
}};

const std::array<RendererState2D::Input, 10> RendererState2D::kLightInputs{{
    {.name = "corner", .buffer = 0, .offset = 0, .format = gpu::Device::VertexFormat::Float2},
    {.name = "instance_area", .buffer = 1, .offset = 0, .format = gpu::Device::VertexFormat::Float4},
    {.name = "instance_color", .buffer = 1, .offset = 16, .format = gpu::Device::VertexFormat::Float4},
    {.name = "instance_shape", .buffer = 1, .offset = 32, .format = gpu::Device::VertexFormat::Float4},
    {.name = "instance_cone", .buffer = 1, .offset = 48, .format = gpu::Device::VertexFormat::Float4},
    {.name = "instance_origin", .buffer = 1, .offset = 64, .format = gpu::Device::VertexFormat::Float4},
    {.name = "instance_range", .buffer = 1, .offset = 80, .format = gpu::Device::VertexFormat::Float4},
    {.name = "instance_shadow_color", .buffer = 1, .offset = 96, .format = gpu::Device::VertexFormat::Float4},
    {.name = "instance_shadow_map", .buffer = 1, .offset = 112, .format = gpu::Device::VertexFormat::Float4},
    {.name = "instance_shadow_axis", .buffer = 1, .offset = 128, .format = gpu::Device::VertexFormat::Float4},
}};

const std::array<RendererState2D::Input, 3> RendererState2D::kMeshInputs{{
    {.name = "position", .buffer = 0, .offset = 0, .format = gpu::Device::VertexFormat::Float2},
    {.name = "texcoord", .buffer = 0, .offset = 8, .format = gpu::Device::VertexFormat::Float2},
    {.name = "color0", .buffer = 0, .offset = 16, .format = gpu::Device::VertexFormat::UByte4Normalized},
}};

const std::array<RendererState2D::Input, 1> RendererState2D::kQuadInputs{{
    {.name = "corner", .buffer = 0, .offset = 0, .format = gpu::Device::VertexFormat::Float2},
}};

// A box reads its frame, its colors, the widths of its sides and the horizontal radii of its corners from its first record, the vertical radii, the exponents of its corners, the colors of its sides and its dashes from its second one, and the places of its gradients from its third one.
const std::array<RendererState2D::Input, 7> RendererState2D::kBoxInputs{{
    {.name = "corner", .buffer = 0, .offset = 0, .format = gpu::Device::VertexFormat::Float2},
    {.name = "box_frame", .buffer = 1, .offset = 0, .format = gpu::Device::VertexFormat::Float4},
    {.name = "box_form", .buffer = 1, .offset = 16, .format = gpu::Device::VertexFormat::Float2},
    {.name = "box_fill", .buffer = 1, .offset = 24, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "box_widths", .buffer = 1, .offset = 32, .format = gpu::Device::VertexFormat::UShort4Normalized},
    {.name = "box_radii_x", .buffer = 1, .offset = 40, .format = gpu::Device::VertexFormat::UShort4Normalized},
    {.name = "box_radii_y", .buffer = 2, .offset = 0, .format = gpu::Device::VertexFormat::UShort4Normalized},
}};

const std::array<RendererState2D::Input, 1> RendererState2D::kBoxBorderInputs{{
    {.name = "box_border", .buffer = 1, .offset = 28, .format = gpu::Device::VertexFormat::UByte4Normalized},
}};

const std::array<RendererState2D::Input, 4> RendererState2D::kBoxSideInputs{{
    {.name = "box_side_top", .buffer = 2, .offset = 16, .format = gpu::Device::VertexFormat::UInt},
    {.name = "box_side_right", .buffer = 2, .offset = 20, .format = gpu::Device::VertexFormat::UInt},
    {.name = "box_side_bottom", .buffer = 2, .offset = 24, .format = gpu::Device::VertexFormat::UInt},
    {.name = "box_side_left", .buffer = 2, .offset = 28, .format = gpu::Device::VertexFormat::UInt},
}};

const std::array<RendererState2D::Input, 1> RendererState2D::kBoxShapeInputs{{
    {.name = "box_exponents", .buffer = 2, .offset = 8, .format = gpu::Device::VertexFormat::Half4},
}};

const std::array<RendererState2D::Input, 1> RendererState2D::kBoxDashInputs{{
    {.name = "box_dash", .buffer = 2, .offset = 32, .format = gpu::Device::VertexFormat::Float4},
}};

const std::array<RendererState2D::Input, 3> RendererState2D::kBoxGradientInputs{{
    {.name = "box_fill_paint", .buffer = 3, .offset = 0, .format = gpu::Device::VertexFormat::Float4},
    {.name = "box_border_paint", .buffer = 3, .offset = 16, .format = gpu::Device::VertexFormat::Float4},
    {.name = "box_paints", .buffer = 3, .offset = 32, .format = gpu::Device::VertexFormat::Float4},
}};

// A shadow reads the frame and the horizontal radii of its box and its color from its first record, and the vertical radii, the exponents of its corners and its offset, blur and spread from its second one.
const std::array<RendererState2D::Input, 7> RendererState2D::kBoxShadowInputs{{
    {.name = "corner", .buffer = 0, .offset = 0, .format = gpu::Device::VertexFormat::Float2},
    {.name = "box_frame", .buffer = 1, .offset = 0, .format = gpu::Device::VertexFormat::Float4},
    {.name = "box_form", .buffer = 1, .offset = 16, .format = gpu::Device::VertexFormat::Float2},
    {.name = "box_fill", .buffer = 1, .offset = 24, .format = gpu::Device::VertexFormat::UByte4Normalized},
    {.name = "box_radii_x", .buffer = 1, .offset = 40, .format = gpu::Device::VertexFormat::UShort4Normalized},
    {.name = "box_radii_y", .buffer = 2, .offset = 0, .format = gpu::Device::VertexFormat::UShort4Normalized},
    {.name = "shadow_shape", .buffer = 2, .offset = 16, .format = gpu::Device::VertexFormat::Float4},
}};

Canvas2D& RendererState2D::getCanvas() {
    if (!canvasOpen) {
        throw std::logic_error("No canvas is active. Call \"beginWorld\", \"beginScreen\" or \"beginTarget\" before drawing.");
    }

    return canvases.back();
}

// A group draws into an image of the frame, which the canvas under the outermost group takes.
bool RendererState2D::isKeptImage() const {
    const Canvas2D& canvas = groups.empty() ? canvases.back() : canvases[groups.front().parent];
    return canvas.kind == Canvas2D::Kind::Target || composer.isKeepingImage();
}

math::Rect2D RendererState2D::getPassRect(const Canvas2D& canvas) const {
    if (canvas.group) {
        const GroupImage2D& group = groupImages[canvas.groupImage];
        return {group.place.x, group.place.y, group.part.width, group.part.height};
    }

    math::Rect2D destination = pixelRect;
    if (canvas.kind == Canvas2D::Kind::Target) {
        destination = {0.0F, 0.0F, canvas.target.getSize().x, canvas.target.getSize().y};
    } else if (canvas.capture != 0) {
        const math::Vec2 size = composer.getCaptureTarget(canvas.capture).getSize();
        destination = {0.0F, 0.0F, size.x, size.y};
    }

    // The edges land on whole pixels, where the GPU places the viewport, so canvases that split a destination share their edges without a gap.
    const math::Rect2D& part = canvas.frame;
    const math::Vec2 first{destination.x + part.x * destination.width, destination.y + part.y * destination.height};
    const math::Vec2 last = first + math::Vec2{part.width * destination.width, part.height * destination.height};
    return math::Rect2D::fromMinMax(math::Vec2::round(first), math::Vec2::round(last));
}

// The view takes canvas units to the units of the view size, which the pass stretches over its pixels.
math::Vec2 RendererState2D::getAxisPixels(const math::Transform2D& placement) {
    const Canvas2D& canvas = getCanvas();
    const math::Vec2 pixels = getPassRect(canvas).getSize() / canvas.viewSize;
    const math::Transform2D view = canvas.view * placement;
    return {std::hypot(view.a, view.b) * pixels.x, std::hypot(view.c, view.d) * pixels.y};
}

TextPainter2D::Target RendererState2D::getTextTarget() {
    return {.pixelsPerUnit = getPixelsPerUnit(), .frame = frame, .shown = getClippedArea()};
}

void RendererState2D::addText(const DrawOrder2D& order, float sortY) {
    for (const TextPainter2D::Batch& batch : painter.getBatches()) {
        addInstances(batch.program, order, batch.texture, batch.instances, sortY);
    }

    painter.clear();
}

float RendererState2D::getPixelsPerUnit() {
    const math::Vec2 axisPixels = getAxisPixels(transform);
    return std::max(axisPixels.x, axisPixels.y);
}

float RendererState2D::getPixelSize() {
    const math::Vec2 axisPixels = getAxisPixels(transform);
    return 1.0F / std::min(axisPixels.x, axisPixels.y);
}

float RendererState2D::getCanvasPixelSize() {
    const math::Vec2 axisPixels = getAxisPixels({});
    return 1.0F / std::min(axisPixels.x, axisPixels.y);
}

std::optional<TextPainter2D::PixelGrid> RendererState2D::getPixelGrid() {
    const Canvas2D& canvas = getCanvas();
    const math::Transform2D view = canvas.view * transform;
    if (view.b != 0.0F || view.c != 0.0F) {
        return std::nullopt;
    }

    const math::Rect2D pass = getPassRect(canvas);
    const math::Vec2 pixels = pass.getSize() / canvas.viewSize;
    return TextPainter2D::PixelGrid{.scale = {view.a * pixels.x, view.d * pixels.y}, .offset = {view.tx * pixels.x + pass.x, view.ty * pixels.y + pass.y}};
}

bool RendererState2D::accepts(const DrawOrder2D& order) {
    return isVisible(order) && transformShows;
}

bool RendererState2D::coversPixels() {
    return transformShows && std::isfinite(getPixelSize());
}

void RendererState2D::place(const math::Transform2D& value) noexcept {
    transform = value;
    transformShows = value.isInvertible() && std::isfinite(value.tx) && std::isfinite(value.ty);
}

// Distortion draws need the distortion map of a composited canvas, and other canvases skip them.
bool RendererState2D::isVisible(const DrawOrder2D& order) {
    const Canvas2D& canvas = getCanvas();
    if (order.distortion > 0.0F && !canvas.isComposited()) {
        return false;
    }

    return (order.visibility & canvas.options.visibilityMask) != 0;
}

// A draw samples its texture as a flat image, so only a material whose shader declares a texture of another type samples an array, a cube or a volume.
void RendererState2D::retain(const graphics::Texture& texture) {
    if (texture.getType() != gpu::Device::TextureType::Flat) {
        throw std::invalid_argument(std::format("A texture of the kind \"{}\" is no image that a draw shows. Give it to a material whose shader samples a texture of that kind.", graphics::Texture::typeName(texture.getType())));
    }

    requireColors(*texture.getResource());
    keep(texture);
}

void RendererState2D::keep(const graphics::Texture& texture) {
    device.retain(texture);
}

void RendererState2D::retain(const std::shared_ptr<StaticBatchResource2D>& batch) {
    if (batch->retainEpoch != epoch) {
        batch->retainEpoch = epoch;
        FrameStorage2D::append(retainedBatches, batch);
    }
}

const graphics::RenderTarget* RendererState2D::findTarget(const Canvas2D& canvas) const {
    if (canvas.group) {
        return nullptr;
    }

    if (canvas.kind == Canvas2D::Kind::Target) {
        return &canvas.target;
    }

    const std::size_t capture = composer.getCurrentDestination();
    return capture != 0 ? &composer.getCaptureTarget(capture) : nullptr;
}

void RendererState2D::requireReadablePostProcess(const Canvas2D& canvas, const graphics::RenderTarget& target) {
    if (!canvas.options.postProcess) {
        return;
    }

    const graphics::TextureResource* image = target.getTexture().getResource().get();
    const PostProcess2D& post = *canvas.options.postProcess;
    bool samples = post.colorLut.getResource().get() == image;
    for (const Material2D& material : post.materials) {
        const MaterialResource2D& resource = *material.getResource();
        samples = samples || std::ranges::any_of(resource.shader.getTextures(), [&resource, image](const graphics::Shader::TextureSlot& slot) { return resource.getTextureAt(slot.slot).getResource().get() == image; });
    }

    if (samples) {
        throw std::invalid_argument("The post-processing of a canvas cannot sample the render target that the canvas draws into. Keep two render targets, and in every frame draw into one of them while the post-processing samples the other.");
    }
}

void RendererState2D::openCanvas(Canvas2D next) {
    closeCanvas();
    const graphics::RenderTarget* target = findTarget(next);
    if (target != nullptr) {
        requireReadablePostProcess(next, *target);
    }

    next.itemBegin = items.size();
    next.itemEnd = items.size();
    next.lightBegin = lights.size();
    next.lightEnd = lights.size();
    next.segmentBegin = segments.size();
    next.segmentEnd = segments.size();
    next.metaballBegin = metaballs.size();
    next.metaballEnd = metaballs.size();

    // A render target canvas renders into its target alone, the other canvases reach the destination that the composer gives them, and a group renders with the canvas it draws over.
    if (!next.group) {
        const std::optional<int> order = next.kind == Canvas2D::Kind::Target ? std::nullopt : std::optional(next.options.order);
        next.entry = entryCanvases.size();
        next.capture = composer.addEntry(frameSource, next.entry, order);
        FrameStorage2D::append(entryCanvases, canvases.size());
    }

    if (target != nullptr && !next.isComposited()) {
        next.destination = target->getTexture().getResource().get();
        next.losesSamples = target->losesSamples();
    }

    FrameStorage2D::append(canvases, std::move(next));
    clipStack.clear();
    clearFades();
    layerOffsets.clear();
    layerOffset = 0;
    canvasOpen = true;
    ++stats.canvases;
}

void RendererState2D::clearPlacement() noexcept {
    place({});
    tint = math::Color::white();
    transforms.clear();
    tints.clear();
    openClips.clear();
}

void RendererState2D::closeCanvas() {
    if (!canvasOpen) {
        return;
    }

    Canvas2D& canvas = canvases.back();
    canvas.itemEnd = items.size();
    canvas.lightEnd = lights.size();
    canvas.segmentEnd = segments.size();
    canvas.metaballEnd = metaballs.size();
    canvasOpen = false;
}

void RendererState2D::resetFrame() {
    instances.clear();
    outlineStrips.clear();
    lastOutline.reset();
    upload.clear();
    splats.clear();
    vertices.clear();
    indices.clear();
    uploadIndices.clear();
    blends.clear();
    glasses.clear();
    glassInstances.clear();
    groups.clear();
    savedClips.clear();
    savedFadeEdges.clear();
    savedFadeMarks.clear();
    savedLayerOffsets.clear();
    groupImages.clear();
    items.clear();
    commands.clear();
    canvases.clear();
    entryCanvases.clear();
    clips.clear();
    clipStack.clear();
    clearFades();
    fadeEdges.clear();
    fades.clear();
    parts.clear();
    layerOffsets.clear();
    shades.clear();
    uniformBytes.clear();
    shadeTextures.clear();
    lights.clear();
    bufferDraws.clear();
    segments.clear();
    metaballs.clear();
    distanceFields.clear();
    retainedBatches.clear();
    retainedMaterials.clear();
    epoch = ++submissions;
    placements.clear();
    shadowCasts.clear();
    sequence = 0;
    layerOffset = 0;
    canvasOpen = false;
}

// Each edge that fades starts at its strength below full coverage and reaches full coverage at the length inside the rectangle, which lies in the coordinates of the transform of the next draw. The draws under a transform without an inverse cover no pixel, so their fade keeps no edge.
void RendererState2D::pushFade(const math::Rect2D& rect, const Renderer2D::Fade& value) {
    const std::array<float, 4> strengths{value.left, value.top, value.right, value.bottom};
    if (!(value.length >= 0.0F) || std::ranges::any_of(strengths, [](float strength) { return !(strength >= 0.0F && strength <= 1.0F); })) {
        throw std::invalid_argument("A fade needs a length of zero or more and strengths from 0 to 1.");
    }

    FrameStorage2D::append(fadeMarks, static_cast<std::uint32_t>(openFadeEdges.size()));
    fadeClip.reset();

    if (value.length <= 0.0F || !transform.isInvertible()) {
        return;
    }

    const math::Transform2D toDraw = transform.getInverse();
    const std::array<std::pair<math::Vec2, float>, 4> sides{{{{1.0F, 0.0F}, rect.x}, {{0.0F, 1.0F}, rect.y}, {{-1.0F, 0.0F}, -rect.getRight()}, {{0.0F, -1.0F}, -rect.getBottom()}}};
    for (std::size_t side = 0; side < sides.size(); ++side) {
        const float rate = strengths[side] / value.length;
        if (rate > 0.0F) {
            const auto& [inward, start] = sides[side];
            const FadeEdge2D edge{.slope = inward * rate, .offset = 1.0F - strengths[side] - start * rate};
            FrameStorage2D::append(openFadeEdges, edge.through(toDraw));
        }
    }
}

void RendererState2D::popFade() {
    if (fadeMarks.empty()) {
        throw std::logic_error("The \"popFade\" call has no matching \"pushFade\".");
    }

    openFadeEdges.resize(fadeMarks.back());
    fadeMarks.pop_back();
    fadeClip.reset();
}

void RendererState2D::clearFades() noexcept {
    openFadeEdges.clear();
    fadeMarks.clear();
    fadeClip.reset();
}

// A draw without a clip takes every open edge. Draws one after the other that take the same edges share their fade, so they can share a draw call.
std::uint32_t RendererState2D::getFade(std::uint32_t clip) {
    if (openFadeEdges.empty()) {
        return 0;
    }

    if (fadeClip == clip) {
        return fade;
    }

    const auto begin = static_cast<std::uint32_t>(fadeEdges.size());
    const math::Rect2D* area = clip == 0 ? nullptr : &clips[clip - 1U];
    FrameStorage2D::reserveFor(fadeEdges, begin + openFadeEdges.size());
    for (const FadeEdge2D& edge : openFadeEdges) {
        if (area == nullptr || reachesInto(edge, *area)) {
            fadeEdges.push_back(edge);
        }
    }

    const auto count = static_cast<std::uint32_t>(fadeEdges.size()) - begin;
    if (count > Renderer2D::kMaxFadeEdges) {
        fadeEdges.resize(begin);
        throw std::length_error(std::format("A draw takes {} edges of the fades around it, and the most it takes is {}. Nest fewer fading areas around it.", count, Renderer2D::kMaxFadeEdges));
    }

    const std::span<const FadeEdge2D> taken = std::span(fadeEdges).subspan(begin);
    const bool repeats = !fades.empty() && std::ranges::equal(std::span(fadeEdges).subspan(fades.back().first, fades.back().second), taken);
    if (count == 0 || repeats) {
        fadeEdges.resize(begin);
    } else {
        FrameStorage2D::append(fades, {begin, count});
    }

    fade = count == 0 ? 0U : static_cast<std::uint32_t>(fades.size());
    fadeClip = clip;
    return fade;
}

// An edge reaches into a clip when it covers one of its corners with less than all.
bool RendererState2D::reachesInto(const FadeEdge2D& edge, const math::Rect2D& area) noexcept {
    const float least = std::min({edge.getCoverage(area.getMin()), edge.getCoverage(area.getMax()), edge.getCoverage({area.x, area.getBottom()}), edge.getCoverage({area.getRight(), area.y})});
    return least < 1.0F;
}

bool RendererState2D::isFaded(const DrawItem2D& item, std::span<const GpuInstance2D> data) const noexcept {
    const bool shape = item.program == Program2D::Shape;
    const bool text = item.program == Program2D::Text || item.program == Program2D::PlainText;
    const bool box = item.program == Program2D::Box || item.program == Program2D::BoxShadow;
    if (!shape && !text && !box && item.program != Program2D::Sprite) {
        return true;
    }

    const auto [begin, count] = fades[item.fade - 1U];
    for (const FadeEdge2D& edge : std::span(fadeEdges).subspan(begin, count)) {
        const FadeEdge2D local = edge.through(item.transform);
        const auto reached = [&local, shape](const GpuInstance2D& instance) { return reachesInto(local, shape ? instance.getShapeBounds() : instance.getBounds()); };
        if (box ? reachesInto(local, BoxInstance2D::getBounds(data, item.program == Program2D::BoxShadow)) : std::ranges::any_of(data, reached)) {
            return true;
        }
    }

    return false;
}

std::uint32_t RendererState2D::getShade(Program2D program, const DrawOrder2D& order, std::span<const graphics::Texture> textures) {
    if (!(order.specular >= 0.0F && order.emission >= 0.0F)) {
        throw std::invalid_argument("A draw needs a specular strength and an emission of zero or more.");
    }

    if (!(order.shininess >= 1.0F && order.shininess <= 255.0F)) {
        throw std::invalid_argument("A draw shininess must be from 1 to 255.");
    }

    Shade2D shade;
    if (order.material.isValid()) {
        MaterialResource2D& material = *order.material.getResource();
        shade.material = &material;
        shade.revision = material.revision;
        shade.version = material.shader.getVersion();
    }

    if (program == Program2D::Recolor) {
        shade.partMask = order.partMask.getResource().get();
    }

    if (program == Program2D::Batch) {
        for (std::size_t index = 0; index < shade.batchTextures.size(); ++index) {
            shade.batchTextures[index] = textures[index + 1 < textures.size() ? index + 1 : 0].getResource().get();
        }
    }

    // Unlit canvases ignore the lighting of draws, so it never splits their commands.
    if (getCanvas().isLit()) {
        shade.normalMap = order.normalMap.getResource().get();
        shade.specular = order.specular;
        shade.shininess = order.shininess;
        shade.emission = order.emission;
        shade.lightMask = order.lightMask;
        shade.layer = static_cast<std::int16_t>(std::clamp(order.layer + layerOffset, lighting2d::Light2D::kLowestLayer, lighting2d::Light2D::kHighestLayer));
        shade.unshaded = order.unshaded;
    }

    if (!shades.empty() && shades.back().matches(shade)) {
        return static_cast<std::uint32_t>(shades.size() - 1);
    }

    if (shade.normalMap != nullptr) {
        retain(order.normalMap);
    }

    if (shade.partMask != nullptr) {
        retain(order.partMask);
    }

    return pushShade(shade, order.material);
}

std::uint32_t RendererState2D::addMaterialShade(const Material2D& material) {
    Shade2D shade;
    shade.material = material.getResource().get();
    shade.revision = shade.material->revision;
    shade.version = shade.material->shader.getVersion();
    return pushShade(shade, material);
}

// A new shade copies the values of its material, so later changes to the material leave the draws made so far alone.
std::uint32_t RendererState2D::pushShade(Shade2D shade, const Material2D& material) {
    if (shade.material != nullptr) {
        if (shade.material->retainEpoch != epoch) {
            shade.material->retainEpoch = epoch;
            FrameStorage2D::append(retainedMaterials, material.getResource());
        }

        shade.uniformBegin = static_cast<std::uint32_t>(uniformBytes.size());
        shade.material->pack(uniformBytes);
        const std::vector<graphics::Shader::TextureSlot>& slots = shade.material->shader.getTextures();
        shade.textureBegin = static_cast<std::uint32_t>(shadeTextures.size());
        FrameStorage2D::reserveFor(shadeTextures, shadeTextures.size() + slots.size());
        for (const graphics::Shader::TextureSlot& slot : slots) {
            const graphics::Texture texture = shade.material->getTextureAt(slot.slot);
            const graphics::Texture& bound = texture.isValid() ? texture : device.getWhiteTexture(slot.type);
            keep(bound);
            shadeTextures.push_back(bound.getResource().get());
        }
    }

    FrameStorage2D::append(shades, shade);
    return static_cast<std::uint32_t>(shades.size() - 1);
}

void RendererState2D::requireReadable(const graphics::TextureResource* texture) {
    if (texture != nullptr && texture == getCanvas().destination) {
        throw std::invalid_argument("A draw cannot sample the render target that its canvas draws into.");
    }
}

void RendererState2D::requireColors(const graphics::TextureResource& texture) {
    if (gpu::ImageInfo::isDepth(texture.getFormat())) {
        throw std::invalid_argument("A draw takes a depth texture only through a material texture of the sample type \"depth\".");
    }

    texture.requireFilterable("The texture of a 2D draw");
}

// Throws when the order asks for something the program cannot draw.
void RendererState2D::checkOrder(Program2D program, const DrawOrder2D& order, std::span<const graphics::Texture> textures, const Canvas2D& canvas) {
    if (order.material.isValid() && (program == Program2D::ImageBlend || program == Program2D::Backdrop || program == Program2D::Metaball || program == Program2D::DistanceField || program == Program2D::ShadowedDistanceField)) {
        throw std::invalid_argument("Image blends, metaballs and distance fields do not take a material.");
    }

    if (graphics::BlendMode::readsBackdrop(order.blend) && program != Program2D::Backdrop) {
        throw std::invalid_argument(std::format("The blend mode \"{}\" mixes with what lies below, which only groups do. Draw inside \"beginGroup\" with that blend instead.", core::EnumNames<graphics::BlendMode::Type>::name(order.blend)));
    }

    if (program == Program2D::Backdrop && canvas.isLit()) {
        throw std::invalid_argument("A group that blends with what lies below draws in a canvas without ambient light.");
    }

    if (program == Program2D::Glass && canvas.losesSamples) {
        throw std::invalid_argument("A glass reads what its canvas drew before it, which a memoryless render target of several samples keeps only inside each pass. Draw the glass into a render target that is not memoryless.");
    }

    if (program == Program2D::Glass && canvas.isLit()) {
        throw std::invalid_argument("A glass draws in a canvas without ambient light. Draw it in a canvas that begins after the lit one.");
    }

    if (order.material.isValid() && program == Program2D::Recolor) {
        throw std::invalid_argument("A draw with a part mask does not take a material.");
    }

    if (order.material.isValid() && program == Program2D::Effect) {
        throw std::invalid_argument("A sprite with an effect does not take a material.");
    }

    if (order.material.isValid() && program == Program2D::GradientText) {
        throw std::invalid_argument("A text with a gradient does not take a material.");
    }

    if (program == Program2D::Batch && textures.size() > 1 && order.normalMap.isValid()) {
        throw std::invalid_argument("A sprite batch with several textures draws without a normal map.");
    }

    const bool distorts = order.distortion > 0.0F;
    if (distorts && program == Program2D::Batch) {
        throw std::invalid_argument("A sprite batch with several textures or sprite data draws without a distortion.");
    }

    if (distorts && program != Program2D::Sprite && program != Program2D::Mesh && program != Program2D::Shape) {
        throw std::invalid_argument("Only sprites, sprite batches, nine-slices, shapes and meshes draw as distortion.");
    }
}

// Throws when a texture of the draw, its part mask or a texture of its material is the image its canvas draws into.
void RendererState2D::requireReadableSources(Program2D program, const DrawOrder2D& order, const graphics::TextureResource* texture, std::span<const graphics::Texture> textures, const Canvas2D& canvas) {
    requireReadable(texture);
    for (const graphics::Texture& batchTexture : textures) {
        requireReadable(batchTexture.getResource().get());
    }

    if (program == Program2D::Recolor) {
        requireReadable(order.partMask.getResource().get());
    }

    if (order.material.isValid() && canvas.destination != nullptr) {
        const MaterialResource2D& material = *order.material.getResource();
        for (const graphics::Shader::TextureSlot& slot : material.shader.getTextures()) {
            requireReadable(material.getTextureAt(slot.slot).getResource().get());
        }
    }
}

DrawItem2D& RendererState2D::addItem(Program2D program, const DrawOrder2D& order, graphics::TextureResource* texture, float standingY, std::span<const graphics::Texture> textures) {
    Canvas2D& current = getCanvas();
    checkOrder(program, order, textures, current);
    requireReadableSources(program, order, texture, textures, current);

    const bool distorts = order.distortion > 0.0F;
    const std::uint32_t clip = clipStack.empty() ? 0U : clipStack.back();

    // The coverage of distortion draws adds up in the distortion map, whatever their blend. A transformed draw stands where its transform moves the point of its standing y on the y axis, and a draw of a list that draws as one thing where the list stands.
    const float standing = listStanding.value_or(transform.apply({0.0F, standingY}).y);
    DrawItem2D item{
        .key = DrawItem2D::makeKey(order, layerOffset, current.options.sort, standing),
        .sortId = order.sortId,
        .sequence = sequence++,
        .program = program,
        .blend = distorts ? graphics::BlendMode::Type::Additive : order.blend,
        .clip = clip,
        .fade = getFade(clip),
        .shade = getShade(program, order, textures),
        .texture = texture,
        .transform = transform,
        .tint = tint,
        .distortion = distorts,
    };

    current.distorted = current.distorted || distorts;
    current.backdrop = current.backdrop || program == Program2D::Backdrop;
    current.glass = current.glass || program == Program2D::Glass;
    return FrameStorage2D::append(items, item);
}

std::optional<math::Rect2D> RendererState2D::getClippedArea() {
    if (clipStack.empty()) {
        return std::nullopt;
    }

    const math::Rect2D shown = clips[clipStack.back() - 1U].expanded(getCanvasPixelSize());
    const math::Transform2D inverse = transform.getInverse();
    const std::array<math::Vec2, 4> corners{inverse.apply(shown.getMin()), inverse.apply({shown.getRight(), shown.y}), inverse.apply(shown.getMax()), inverse.apply({shown.x, shown.getBottom()})};
    return math::Geometry2D::bounds(corners);
}

// The programs whose draws take a second record for each quad keep it right after the quad, and a box and its shadow are one quad with all of their records.
bool RendererState2D::isShown(Program2D program, const DrawOrder2D& order, std::span<const GpuInstance2D> data) {
    const std::optional<math::Rect2D> area = order.material.isValid() || program == Program2D::Effect ? std::nullopt : getClippedArea();
    if (!area) {
        return true;
    }

    if (program == Program2D::Box || program == Program2D::BoxShadow) {
        return area->intersects(BoxInstance2D::getBounds(data, program == Program2D::BoxShadow));
    }

    const bool paired = program == Program2D::Recolor || program == Program2D::GradientText;
    for (std::size_t index = 0; index < data.size(); index += paired ? 2 : 1) {
        if (area->intersects(program == Program2D::Shape ? data[index].getShapeBounds() : data[index].getBounds())) {
            return true;
        }
    }

    return false;
}

bool RendererState2D::isShown(const DrawOrder2D& order, std::span<const GpuVertex2D> meshVertices) {
    const std::optional<math::Rect2D> area = order.material.isValid() ? std::nullopt : getClippedArea();
    if (!area) {
        return true;
    }

    math::Vec2 low{meshVertices.front().position[0], meshVertices.front().position[1]};
    math::Vec2 high = low;
    for (const GpuVertex2D& vertex : meshVertices) {
        const math::Vec2 position{vertex.position[0], vertex.position[1]};
        low = math::Vec2::min(low, position);
        high = math::Vec2::max(high, position);
    }

    return area->intersects(math::Rect2D::fromMinMax(low, high));
}

DrawItem2D* RendererState2D::addInstances(Program2D program, const DrawOrder2D& order, const graphics::Texture& texture, std::span<const GpuInstance2D> data, float standingY, std::uint8_t features) {
    if (!isShown(program, order, data)) {
        return nullptr;
    }

    retain(texture);
    DrawItem2D& item = addItem(program, order, texture.getResource().get(), standingY);
    item.features = features;
    item.first = static_cast<std::uint32_t>(instances.size());
    item.count = static_cast<std::uint32_t>(data.size());
    FrameStorage2D::reserveFor(instances, instances.size() + data.size());
    instances.insert(instances.end(), data.begin(), data.end());
    if (item.distortion) {
        scaleCoverage(std::span(instances).subspan(item.first), program, order.distortion);
    }

    item.even = program == Program2D::Shape && std::ranges::all_of(data, &GpuInstance2D::isEvenShape);
    if (item.fade != 0 && !isFaded(item, data)) {
        item.fade = 0;
    }

    if (program != Program2D::Shape && program != Program2D::Box && program != Program2D::BoxShadow) {
        stats.sprites += program == Program2D::Recolor || program == Program2D::Effect || program == Program2D::GradientText ? data.size() / 2 : data.size();
    }

    return &item;
}

// The vertex stage looks a corner up mirrored first and with its axes swapped last, so the strip swaps first and mirrors last to put each corner of the outline where the quad shows it. The strip goes from side to side across the polygon, which a convex polygon allows.
void RendererState2D::addOutline(DrawItem2D& item, const std::shared_ptr<const graphics::ImageOutline>& outline, const graphics::Texture& texture, const SpriteInstance2D& sprite) {
    // A sprite drawn smaller than its source reads the mipmap past its size, unless the next level weighs less than the GPU tells apart, as the rounding of a sprite in its own size makes it.
    constexpr float kLeastBlend = 1.0F / 512.0F;
    std::size_t level = 0;
    if (texture.getOptions().mipmaps.value_or(false)) {
        const float texels = getTexelsPerPixel(sprite);
        for (float texel = 1.0F + kLeastBlend; texels > texel && level < outline->getLevelCount(); texel *= 2.0F) {
            ++level;
        }
    }

    const SpriteFlip2D flip = sprite.flip;
    const std::span<const math::Vec2> outlineCorners = outline->getCorners(level);
    item.cornerCount = static_cast<std::uint32_t>(outlineCorners.size());
    if (outlineCorners.empty()) {
        return;
    }

    if (outline == lastOutline && flip == lastFlip && level == lastLevel) {
        item.cornerFirst = lastCornerFirst;
        return;
    }

    lastOutline = outline;
    lastFlip = flip;
    lastLevel = level;
    lastCornerFirst = static_cast<std::uint32_t>(outlineStrips.size() / 2);
    item.cornerFirst = lastCornerFirst;
    FrameStorage2D::reserveFor(outlineStrips, outlineStrips.size() + outlineCorners.size() * 2);

    std::size_t front = 0;
    std::size_t back = outlineCorners.size() - 1;
    writeCorner(outlineCorners[front], flip);
    for (bool fromFront = true; front < back; fromFront = !fromFront) {
        writeCorner(fromFront ? outlineCorners[++front] : outlineCorners[back--], flip);
    }
}

// The two axes of the quad reach the destination turned and tilted by the sprite and moved by the view, as two sides of a parallelogram for each pixel of the source. The shortest way across that parallelogram is the smallest stretch of the two axes, the area over the largest stretch.
float RendererState2D::getTexelsPerPixel(const SpriteInstance2D& sprite) {
    const Canvas2D& canvas = getCanvas();
    const math::Vec2 pixels = getPassRect(canvas).getSize() / canvas.viewSize;
    const float cosine = std::cos(sprite.rotation);
    const float sine = std::sin(sprite.rotation);
    const float shortening = std::cos(sprite.tilt);
    const math::Transform2D turn{.a = cosine, .b = sine * shortening, .c = -sine, .d = cosine * shortening};
    const math::Transform2D placed = canvas.view * transform * turn;

    // The columns of the source run down the quad of a sprite mirrored across its diagonal.
    const math::Vec2 shown = sprite.flip.diagonal ? math::Vec2{sprite.source.height, sprite.source.width} : sprite.source.getSize();
    const math::Vec2 across = placed.applyVector({sprite.size.x / shown.x, 0.0F}) * pixels;
    const math::Vec2 down = placed.applyVector({0.0F, sprite.size.y / shown.y}) * pixels;
    const float area = std::fabs(across.x * down.y - across.y * down.x);
    const float sum = across.getLengthSquared() + down.getLengthSquared();
    const float largest = std::sqrt((sum + std::sqrt(std::max(0.0F, sum * sum - 4.0F * area * area))) * 0.5F);
    return largest / area;
}

void RendererState2D::writeCorner(math::Vec2 corner, SpriteFlip2D flip) {
    math::Vec2 placed = flip.diagonal ? math::Vec2{corner.y, corner.x} : corner;
    if (flip.horizontal) {
        placed.x = 1.0F - placed.x;
    }
    if (flip.vertical) {
        placed.y = 1.0F - placed.y;
    }

    outlineStrips.push_back(placed.x);
    outlineStrips.push_back(placed.y);
}

void RendererState2D::addShape(const Shape2D& shape, const DrawOrder2D& order) {
    const graphics::Texture& texture = shape.texture.isValid() ? shape.texture : white;
    const math::Vec2 half = shape.bounds.getSize() * 0.5F;
    const float lowest = shape.bounds.getCenter().y + std::fabs(std::sin(shape.rotation)) * half.x + std::fabs(std::cos(shape.rotation)) * half.y;
    if (DrawItem2D* const item = addShapeInstance(shape, texture, getPixelSize() + shape.softness * 0.5F, order, lowest)) {
        item->part = getPart(shape);
    }
}

// The rectangle and the band share no pixel, so their order never shows.
DrawItem2D* RendererState2D::addShapeInstance(const Shape2D& shape, const graphics::Texture& texture, float margin, const DrawOrder2D& order, float standingY) {
    const std::optional<math::Rect2D> middle = getMiddle(shape, order);
    if (middle) {
        const GpuInstance2D filled = GpuInstance2D::make(*white.getResource(), {.position = middle->getMin(), .size = middle->getSize(), .pivot = {}, .color = shape.color});
        addInstances(Program2D::Sprite, order, white, std::span(&filled, 1), standingY);
    }

    const GpuInstance2D packed = GpuInstance2D::makeShape(shape, margin);
    DrawItem2D* const item = addInstances(Program2D::Shape, order, texture, std::span(&packed, 1), standingY);
    if (item != nullptr && middle) {
        addBand(*item, shape, margin, *middle);
    }

    return item;
}

// The middle lies past the border, the fade of the edge and the corners. Its sides move in to the edges of pixels, so the rectangle and the band meet between pixels and each pixel draws once.
std::optional<math::Rect2D> RendererState2D::getMiddle(const Shape2D& shape, const DrawOrder2D& order) {
    const bool plain = shape.kind == Shape2D::Kind::Rectangle && !shape.texture.isValid() && shape.rotation == 0.0F && shape.sweep >= math::Math::kTau;
    const bool opaque = order.blend == graphics::BlendMode::Type::Alpha && shape.color.a >= 1.0F && tint.a >= 1.0F;
    if (!plain || !opaque || order.material.isValid() || order.distortion > 0.0F || getCanvas().isLit()) {
        return std::nullopt;
    }

    const std::optional<TextPainter2D::PixelGrid> grid = getPixelGrid();
    if (!grid || grid->scale.x <= 0.0F || grid->scale.y <= 0.0F) {
        return std::nullopt;
    }

    const float inset = std::max(std::ranges::max(shape.radii), shape.borderWidth + std::max(getPixelSize(), shape.softness) * 0.5F);
    const math::Rect2D covered = shape.bounds.expanded(-inset);
    const math::Vec2 low = covered.getMin() * grid->scale + grid->offset;
    const math::Vec2 high = covered.getMax() * grid->scale + grid->offset;
    const math::Vec2 first{std::ceil(low.x), std::ceil(low.y)};
    const math::Vec2 last{std::floor(high.x), std::floor(high.y)};
    const math::Vec2 pixels = last - first;
    if (pixels.x <= 0.0F || pixels.y <= 0.0F || pixels.x * pixels.y < kLeastMiddlePixels) {
        return std::nullopt;
    }

    return math::Rect2D::fromMinMax((first - grid->offset) / grid->scale, (last - grid->offset) / grid->scale);
}

// The strip runs around the quad between its corners and those of the middle, as shares of the quad, whose margin the instance holds as a half float.
void RendererState2D::addBand(DrawItem2D& item, const Shape2D& shape, float margin, const math::Rect2D& middle) {
    const float reach = math::HalfFloat::toFloat(math::HalfFloat::fromFloat(margin));
    const math::Rect2D reached = shape.bounds.expanded(reach);
    const math::Vec2 low = (middle.getMin() - reached.getMin()) / reached.getSize();
    const math::Vec2 high = (middle.getMax() - reached.getMin()) / reached.getSize();
    const std::array<math::Vec2, kRingCorners> corners{{{0.0F, 0.0F}, low, {1.0F, 0.0F}, {high.x, low.y}, {1.0F, 1.0F}, high, {0.0F, 1.0F}, {low.x, high.y}, {0.0F, 0.0F}, low}};

    item.cornerFirst = static_cast<std::uint32_t>(outlineStrips.size() / 2);
    item.cornerCount = kRingCorners;
    FrameStorage2D::reserveFor(outlineStrips, outlineStrips.size() + corners.size() * 2);
    for (const math::Vec2 corner : corners) {
        writeCorner(corner, {});
    }
}

math::Rect2D RendererState2D::getTexturePart(const Shape2D& shape) noexcept {
    if (!shape.texture.isValid() || shape.source.isEmpty()) {
        return kWholeTexture;
    }

    const math::Vec2 size = shape.texture.getSize();
    return {shape.source.x / size.x, shape.source.y / size.y, shape.source.width / size.x, shape.source.height / size.y};
}

// Shapes that show the same part one after the other share its index, so they can share a draw call.
std::uint32_t RendererState2D::getPart(const Shape2D& shape) {
    const math::Rect2D part = getTexturePart(shape);
    if (part == kWholeTexture) {
        return 0;
    }

    if (parts.empty() || !(parts.back() == part)) {
        FrameStorage2D::append(parts, part);
    }

    return static_cast<std::uint32_t>(parts.size());
}

void RendererState2D::addBox(const math::Rect2D& rect, const Box2D& box, const DrawOrder2D& order) {
    const float margin = getPixelSize();
    const BoxInstance2D::Part body = BoxInstance2D::layOut(rect, box);
    const float standing = body.frame.getBottom();
    for (auto shadow = box.shadows.rbegin(); shadow != box.shadows.rend(); ++shadow) {
        if (!shadow->inset) {
            addBoxShadow(body, *shadow, margin, order, standing);
        }
    }

    if (BoxInstance2D::isVisible(body)) {
        addBoxPart(body, margin, order, standing);
    }

    const bool insets = std::ranges::any_of(box.shadows, &Box2D::Shadow::inset);
    const BoxInstance2D::Part padding = insets ? BoxInstance2D::getPadding(body) : BoxInstance2D::Part{};
    for (auto shadow = box.shadows.rbegin(); shadow != box.shadows.rend() && !padding.frame.isEmpty(); ++shadow) {
        if (shadow->inset) {
            addBoxShadow(padding, *shadow, margin, order, standing);
        }
    }

    if (const std::optional<BoxInstance2D::Part> outline = BoxInstance2D::layOutOutline(body, box.outline); outline && BoxInstance2D::isVisible(*outline)) {
        addBoxPart(*outline, margin, order, standing);
    }
}

// A part that the shape program draws records the instance of its shape, as `drawShape` does, and any other part records the records of the variant of its features, with the ramps of its gradients as its texture.
void RendererState2D::addBoxPart(const BoxInstance2D::Part& part, float margin, const DrawOrder2D& order, float standingY) {
    if (const std::optional<Shape2D> shape = BoxInstance2D::asShape(part)) {
        addShapeInstance(*shape, white, margin, order, standingY);
        return;
    }

    const std::uint8_t features = BoxInstance2D::getFeatures(part);
    const bool gradient = (features & BoxInstance2D::kGradientFeature) != 0;
    BoxInstance2D::Rows rows;
    if (gradient && part.fillGradient != nullptr) {
        rows.fill = GradientRamps2D::getRowCenter(ramps.find(*part.fillGradient, frame));
    }

    if (gradient && part.borderGradient != nullptr) {
        rows.border = GradientRamps2D::getRowCenter(ramps.find(*part.borderGradient, frame));
    }

    std::array<GpuInstance2D, 3> records{};
    const std::span<GpuInstance2D> packed = std::span(records).first(BoxInstance2D::getRecordCount(features));
    BoxInstance2D::pack(packed, part, features, margin, rows);
    addInstances(Program2D::Box, order, gradient ? ramps.getTexture() : white, packed, standingY, features);
}

void RendererState2D::addBoxShadow(const BoxInstance2D::Part& part, const Box2D::Shadow& shadow, float margin, const DrawOrder2D& order, float standingY) {
    if (!(shadow.color.a > 0.0F)) {
        return;
    }

    std::array<GpuInstance2D, BoxInstance2D::kShadowRecords> records{};
    BoxInstance2D::packShadow(records, part, shadow, margin);
    const auto features = static_cast<std::uint8_t>(BoxInstance2D::getFeatures(part) & BoxInstance2D::kShapeFeature);
    addInstances(Program2D::BoxShadow, order, white, records, standingY, features);
}

void RendererState2D::addGlass(const Shape2D& shape, const Glass2D& glass, const DrawOrder2D& order) {
    const float margin = getPixelSize() + shape.softness * 0.5F;
    recordGlass(shape, glass, margin, order).instance = static_cast<std::uint32_t>(glassInstances.size());
    FrameStorage2D::append(glassInstances, GpuInstance2D::makeShape(shape, margin));
}

// The program turns the normals of the triangles with the shape. The indices wait among those of the meshes until the glass draws, and the tint of the draw reaches its colors through its uniforms.
void RendererState2D::addPolygonGlass(const Shape2D& shape, const Glass2D& glass, const PathTessellation2D::Triangles& triangles, const math::Transform2D& placement, const DrawOrder2D& order) {
    if (triangles.indices.empty()) {
        return;
    }

    const float pixel = getPixelSize();
    const math::Vec2 size = shape.bounds.getSize();
    GlassDraw2D& draw = recordGlass(shape, glass, pixel + shape.softness * 0.5F, order);
    draw.polygon = GlassDraw2D::Polygon{
        .first = static_cast<std::uint32_t>(indices.size()),
        .count = static_cast<std::uint32_t>(triangles.indices.size()),
        .fill = shape.color,
        .border = shape.borderColor,
        .borderWidth = shape.borderWidth,
        .ramp = std::max(pixel, shape.softness),
        .half = std::min(size.x, size.y) * 0.5F,
        .rotation = shape.rotation,
    };

    const auto base = static_cast<std::uint32_t>(vertices.size());
    FrameStorage2D::reserveFor(vertices, vertices.size() + triangles.vertices.size());
    for (const GpuVertex2D& vertex : triangles.vertices) {
        const math::Vec2 position = placement.apply({vertex.position[0], vertex.position[1]});
        vertices.push_back({{position.x, position.y}, {vertex.uv[0], vertex.uv[1]}, vertex.color});
    }

    FrameStorage2D::reserveFor(indices, indices.size() + triangles.indices.size());
    for (const std::uint32_t index : triangles.indices) {
        indices.push_back(base + index);
    }
}

// The glass reads the corners of its turned rectangle, moved out by the reach of its quad, where its edge fades, and by its refraction, which reads that far past the edge, placed in its canvas by the transform of the draw.
GlassDraw2D& RendererState2D::recordGlass(const Shape2D& shape, const Glass2D& glass, float margin, const DrawOrder2D& order) {
    const math::Vec2 center = shape.bounds.getCenter();
    const math::Vec2 half = shape.bounds.getSize() * 0.5F + math::Vec2{margin + glass.refraction, margin + glass.refraction};
    const float cosine = std::cos(shape.rotation);
    const float sine = std::sin(shape.rotation);
    std::array<math::Vec2, 4> corners{math::Vec2{-half.x, -half.y}, math::Vec2{half.x, -half.y}, math::Vec2{half.x, half.y}, math::Vec2{-half.x, half.y}};
    for (math::Vec2& corner : corners) {
        corner = transform.apply(center + math::Vec2{corner.x * cosine - corner.y * sine, corner.x * sine + corner.y * cosine});
    }

    const float lowest = center.y + std::fabs(sine) * shape.bounds.width * 0.5F + std::fabs(cosine) * shape.bounds.height * 0.5F;

    const float pixels = getPixelsPerUnit();
    std::optional<BlurDraw2D> progressive;
    if (glass.blurMap && glass.blurMap->blurs()) {
        const math::Transform2D turned = math::Transform2D::translation(center) * math::Transform2D::rotation(shape.rotation) * math::Transform2D::translation(-center);
        progressive = makeProgressiveBlur(*glass.blurMap, glass.blur, glass.blurMap->area ? BlurPyramid2D::place(*glass.blurMap->area) : turned * BlurPyramid2D::place(shape.bounds));
    }

    DrawItem2D& item = addItem(Program2D::Glass, order, white.getResource().get(), lowest);
    item.first = static_cast<std::uint32_t>(glasses.size());
    item.count = 1;
    FrameStorage2D::append(glasses, {.glass = glass, .corners = corners, .blurPixels = progressive ? progressive->getLargestRadius() : glass.blur * pixels, .refractionPixels = glass.refraction * pixels, .progressive = std::move(progressive)});
    return glasses.back();
}

// The radii of the map and its area follow the transforms pushed around the draw.
BlurDraw2D RendererState2D::makeProgressiveBlur(const BlurMap2D& map, float radius, const std::optional<math::Transform2D>& area) {
    const float pixels = getPixelsPerUnit();
    BlurDraw2D draw{.map = map, .radius = radius * pixels};
    draw.map.scale(pixels);
    if (area) {
        draw.area = transform * *area;
    }

    if (map.image.isValid()) {
        retain(map.image);
    }

    return draw;
}

void RendererState2D::scaleCoverage(std::span<GpuInstance2D> data, Program2D program, float distortion) noexcept {
    for (GpuInstance2D& instance : data) {
        if (program == Program2D::Shape) {
            instance.fadeShape(distortion);
        } else {
            instance.fade(distortion);
        }
    }
}

void RendererState2D::scaleCoverage(std::span<GpuVertex2D> data, float distortion) noexcept {
    for (GpuVertex2D& vertex : data) {
        const auto alpha = static_cast<float>(vertex.color >> 24U) * distortion;
        vertex.color = (vertex.color & 0x00FFFFFFU) | (static_cast<std::uint32_t>(std::lround(std::min(alpha, 255.0F))) << 24U);
    }
}

void RendererState2D::addMesh(const graphics::Texture& texture, std::span<const GpuVertex2D> meshVertices, std::span<const std::uint32_t> meshIndices, const DrawOrder2D& order, std::optional<float> standingY) {
    if (meshVertices.empty() || meshIndices.empty() || !isShown(order, meshVertices)) {
        return;
    }

    const auto lowest = std::max_element(meshVertices.begin(), meshVertices.end(), [](const GpuVertex2D& lhs, const GpuVertex2D& rhs) { return lhs.position[1] < rhs.position[1]; });
    retain(texture);
    DrawItem2D& item = addItem(Program2D::Mesh, order, texture.getResource().get(), standingY.value_or(lowest->position[1]));
    const auto base = static_cast<std::uint32_t>(vertices.size());
    item.first = static_cast<std::uint32_t>(indices.size());
    item.count = static_cast<std::uint32_t>(meshIndices.size());
    FrameStorage2D::reserveFor(vertices, vertices.size() + meshVertices.size());
    vertices.insert(vertices.end(), meshVertices.begin(), meshVertices.end());
    if (item.distortion) {
        scaleCoverage(std::span(vertices).subspan(base), order.distortion);
    }

    FrameStorage2D::reserveFor(indices, indices.size() + meshIndices.size());
    for (const std::uint32_t index : meshIndices) {
        indices.push_back(base + index);
    }
}

void RendererState2D::addPlacedMesh(const graphics::Texture& texture, std::span<const GpuVertex2D> meshVertices, std::span<const std::uint32_t> meshIndices, const math::Transform2D& placement, const DrawOrder2D& order, float standingY, const math::Rect2D& part) {
    std::vector<GpuVertex2D>& packed = scratchVertices;
    packed.assign(meshVertices.begin(), meshVertices.end());
    for (GpuVertex2D& vertex : packed) {
        const math::Vec2 position = placement.apply({vertex.position[0], vertex.position[1]});
        vertex.position[0] = position.x;
        vertex.position[1] = position.y;
        vertex.uv = {part.x + vertex.uv[0] * part.width, part.y + vertex.uv[1] * part.height};
    }

    addMesh(texture, packed, meshIndices, order, standingY);
}

// The color of a straight blend is the same on every vertex, so only the others fade it for each one.
void RendererState2D::addTintedMesh(const graphics::Texture& texture, std::span<const GpuVertex2D> meshVertices, std::span<const std::uint32_t> meshIndices, math::Color color, const math::Transform2D& placement, const DrawOrder2D& order) {
    const std::uint32_t rgb = color.toRgba8() & 0x00FFFFFFU;
    const float alpha = std::clamp(color.a, 0.0F, 1.0F);
    const EdgeColor2D edges(order.blend);
    std::vector<GpuVertex2D>& packed = scratchVertices;
    packed.clear();
    FrameStorage2D::reserveFor(packed, meshVertices.size());
    for (const GpuVertex2D& vertex : meshVertices) {
        const math::Vec2 position = placement.apply({vertex.position[0], vertex.position[1]});
        const std::uint32_t share = vertex.color >> 24U;
        const auto coverage = static_cast<std::uint32_t>(std::lround(static_cast<float>(share) * alpha));
        const std::uint32_t shown = edges.isPremultiplied() ? edges.fade(color, static_cast<float>(share) / 255.0F).toRgba8() & 0x00FFFFFFU : rgb;
        packed.push_back({{position.x, position.y}, {vertex.uv[0], vertex.uv[1]}, shown | (coverage << 24U)});
    }

    addMesh(texture, packed, meshIndices, order);
}

// The program, the blend, the target, the color format and sample count of the pass and the features of the variant each take a byte of the key, so no value of one reaches the bits of another.
std::uint64_t RendererState2D::pipelineKey(Program2D program, std::uint8_t blend, PassTarget2D target, const PassLayout2D& layout, std::uint8_t features) noexcept {
    const std::uint64_t format = static_cast<std::uint64_t>(layout.color) << 24U;
    const std::uint64_t samples = static_cast<std::uint64_t>(layout.samples) << 32U;
    const std::uint64_t variant = static_cast<std::uint64_t>(features) << 40U;
    return static_cast<std::uint64_t>(program) | (static_cast<std::uint64_t>(blend) << 8U) | (static_cast<std::uint64_t>(target) << 16U) | format | samples | variant;
}

RendererState2D::OutputColors RendererState2D::getOutputColors(graphics::BlendMode::Type mode) noexcept {
    using Mode = graphics::BlendMode::Type;
    if (mode == Mode::Multiply || mode == Mode::Screen) {
        return OutputColors::Premultiply;
    }

    return mode == Mode::Premultiplied ? OutputColors::Premultiplied : OutputColors::Straight;
}

bool RendererState2D::isLitPass(PassTarget2D target) noexcept {
    return target == PassTarget2D::LitScene || target == PassTarget2D::LitColors;
}

bool RendererState2D::isSmall(Program2D program, std::uint8_t features) noexcept {
    return features != 0 && (program == Program2D::Sprite || program == Program2D::Mesh || program == Program2D::Shape || program == Program2D::PlainText);
}

bool RendererState2D::writesPremultiplied(Program2D program, std::uint8_t features) noexcept {
    return features != 0 && (program == Program2D::Shape || program == Program2D::PlainText);
}

gpu::Device::Blend RendererState2D::blendState(graphics::BlendMode::Type mode) noexcept {
    using Mode = graphics::BlendMode::Type;
    using Factor = gpu::Device::BlendFactor;
    switch (mode) {
    case Mode::Alpha:
        return {.enabled = true, .sourceColor = Factor::SourceAlpha, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha};
    case Mode::Additive:
        return {.enabled = true, .sourceColor = Factor::SourceAlpha, .destinationColor = Factor::One, .sourceAlpha = Factor::One, .destinationAlpha = Factor::One};
    case Mode::Multiply:
        return {.enabled = true, .sourceColor = Factor::DestinationColor, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha};
    case Mode::Screen:
        return {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceColor, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha};
    case Mode::Premultiplied:
        return {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha};
    case Mode::Erase:
        return {.enabled = true, .sourceColor = Factor::Zero, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::Zero, .destinationAlpha = Factor::OneMinusSourceAlpha};
    // The modes that mix with what lies below replace the pixels with what the backdrop program computed.
    case Mode::Opaque:
    case Mode::Overlay:
    case Mode::Darken:
    case Mode::Lighten:
    case Mode::ColorDodge:
    case Mode::ColorBurn:
    case Mode::HardLight:
    case Mode::SoftLight:
    case Mode::Difference:
    case Mode::Exclusion:
        return {};
    }

    return {};
}

gpu::Device::Blend RendererState2D::lightBlend(std::uint8_t blend) noexcept {
    using Factor = gpu::Device::BlendFactor;
    switch (static_cast<lighting2d::Light2D::Blend>(blend)) {
    case lighting2d::Light2D::Blend::Add:
        return {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::One};
    case lighting2d::Light2D::Blend::Subtract:
        return {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::One, .colorOperation = gpu::Device::BlendOperation::ReverseSubtract};
    case lighting2d::Light2D::Blend::Mix:
        return {.enabled = true, .sourceColor = Factor::SourceAlpha, .destinationColor = Factor::OneMinusSourceAlpha};
    case lighting2d::Light2D::Blend::Max:
        return {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::One, .colorOperation = gpu::Device::BlendOperation::Maximum};
    }

    return {};
}

// A glass with a polygon reads its triangles as a mesh does. A recolored sprite, a sprite with an effect, a sprite of a batch and a glyph with a gradient take two records of the instance stream, the sprite or glyph and then its part colors, its effect, its data or its gradient, which two buffers read at the same instance.
RendererState2D::Layout RendererState2D::describeLayout(Program2D program, std::uint8_t features) {
    constexpr int kCorner = 8;
    constexpr int kInstance = static_cast<int>(sizeof(GpuInstance2D));
    constexpr int kPaired = 2 * kInstance;
    Layout layout;
    const bool polygon = program == Program2D::Glass && (features & GlassDraw2D::kPolygonFeature) != 0;
    switch (polygon ? Program2D::Mesh : program) {
    case Program2D::Mesh:
        layout.buffers[0] = {.stride = static_cast<int>(sizeof(GpuVertex2D))};
        layout.bufferCount = 1;
        layout.inputs[0] = kMeshInputs;
        layout.primitive = gpu::Device::Primitive::Triangles;
        layout.indexType = gpu::Device::IndexType::Uint32;
        return layout;
    case Program2D::Box:
    case Program2D::BoxShadow:
        return describeBoxLayout(program, features);
    case Program2D::ImageBlend:
    case Program2D::Backdrop:
    case Program2D::Metaball:
    case Program2D::DistanceField:
    case Program2D::ShadowedDistanceField:
        layout.buffers[0] = {.stride = kCorner};
        layout.bufferCount = 1;
        layout.inputs[0] = kQuadInputs;
        return layout;
    case Program2D::Light:
    case Program2D::ShadowedLight:
    case Program2D::UniformLight:
    case Program2D::ShadowedUniformLight:
        layout.buffers[0] = {.stride = kCorner};
        layout.buffers[1] = {.stride = static_cast<int>(sizeof(LightInstance2D)), .perInstance = true};
        layout.bufferCount = 2;
        layout.inputs[0] = kLightInputs;
        return layout;
    case Program2D::Composite:
    case Program2D::LitComposite:
    case Program2D::Filter:
    case Program2D::ProgressiveBlur:
    case Program2D::MappedBlur:
        layout.primitive = gpu::Device::Primitive::Triangles;
        return layout;
    case Program2D::Recolor:
    case Program2D::Effect:
    case Program2D::Batch:
    case Program2D::GradientText:
        layout.buffers[0] = {.stride = kCorner};
        layout.buffers[1] = {.stride = kPaired, .perInstance = true};
        layout.buffers[2] = {.stride = kPaired, .perInstance = true};
        layout.bufferCount = 3;
        layout.inputs[0] = getPairedInputs(program);
        return layout;
    case Program2D::Shape:
    case Program2D::Glass:
    case Program2D::Sprite:
    case Program2D::Text:
    case Program2D::PlainText:
        break;
    }

    layout.buffers[0] = {.stride = kCorner};
    layout.buffers[1] = {.stride = kInstance, .perInstance = true};
    layout.bufferCount = 2;
    layout.inputs[0] = program == Program2D::Shape || program == Program2D::Glass ? std::span<const Input>(kShapeInputs) : std::span<const Input>(kSpriteInputs);
    return layout;
}

// A box reads two records of the instance stream, or three with a gradient, and a shadow two, which buffers of the same instances read one record apart. Each feature adds the inputs of its variant.
RendererState2D::Layout RendererState2D::describeBoxLayout(Program2D program, std::uint8_t features) {
    constexpr int kCorner = 8;
    constexpr int kInstance = static_cast<int>(sizeof(GpuInstance2D));
    const bool shadow = program == Program2D::BoxShadow;
    const std::size_t records = shadow ? BoxInstance2D::kShadowRecords : BoxInstance2D::getRecordCount(features);
    const int stride = static_cast<int>(records) * kInstance;

    Layout layout;
    layout.buffers[0] = {.stride = kCorner};
    for (std::size_t record = 0; record < records; ++record) {
        layout.buffers[record + 1] = {.stride = stride, .perInstance = true};
    }

    layout.bufferCount = records + 1;
    std::size_t group = 0;
    layout.inputs[group++] = shadow ? std::span<const Input>(kBoxShadowInputs) : std::span<const Input>(kBoxInputs);
    if ((features & BoxInstance2D::kShapeFeature) != 0) {
        layout.inputs[group++] = kBoxShapeInputs;
    }

    if (shadow) {
        return layout;
    }

    layout.inputs[group++] = (features & BoxInstance2D::kSidesFeature) != 0 ? std::span<const Input>(kBoxSideInputs) : std::span<const Input>(kBoxBorderInputs);
    if ((features & BoxInstance2D::kDashedFeature) != 0) {
        layout.inputs[group++] = kBoxDashInputs;
    }

    if ((features & BoxInstance2D::kGradientFeature) != 0) {
        layout.inputs[group] = kBoxGradientInputs;
    }

    return layout;
}

std::span<const RendererState2D::Input> RendererState2D::getPairedInputs(Program2D program) noexcept {
    if (program == Program2D::Recolor) {
        return kRecolorInputs;
    }

    if (program == Program2D::Effect) {
        return kEffectInputs;
    }

    if (program == Program2D::GradientText) {
        return kGradientTextInputs;
    }

    return kBatchInputs;
}

RendererState2D::Targets RendererState2D::describeTargets(std::uint8_t blend, PassTarget2D target, const PassLayout2D& layout, bool premultiplied) const {
    using Mode = graphics::BlendMode::Type;
    using Factor = gpu::Device::BlendFactor;
    const auto mode = static_cast<Mode>(blend);
    gpu::Device::Blend blending = blend == kOverdrawBlend ? gpu::Device::Blend{.enabled = true, .sourceColor = Factor::Zero, .destinationColor = Factor::BlendColor, .sourceAlpha = Factor::Zero, .destinationAlpha = Factor::One} : blendState(mode);
    if (premultiplied && blending.sourceColor == Factor::SourceAlpha) {
        blending.sourceColor = Factor::One;
    }

    const gpu::Device::PixelFormat offscreen = device.getOffscreenFormat();
    Targets targets;
    switch (target) {
    case PassTarget2D::Swapchain:
        // The swapchain of an opaque window keeps the alpha of its clear, so no blend can let the desktop through.
        targets.colors[0] = {.writeMask = gpu::Device::ColorMask::Rgb, .blend = blending};
        return targets;
    case PassTarget2D::TransparentSwapchain:
        targets.colors[0] = {.blend = blending};
        return targets;
    case PassTarget2D::Offscreen:
        targets.colors[0] = {.format = layout.color, .blend = blending};
        return targets;
    case PassTarget2D::LightMap:
        targets.colors[0] = {.format = lightFormat, .writeMask = gpu::Device::ColorMask::Rgb, .blend = lightBlend(blend)};
        return targets;
    case PassTarget2D::LitScene:
    case PassTarget2D::LitColors:
        break;
    }

    // Every color of a lit pass takes the blend and the write mask of the draw, as OpenGL applies them to every color of a pass, and the shader library writes what keeps the emission, the surface and the info as they were where a draw must leave them. The scene and the emission take the format of the pass, which holds the range of the canvas, and the surface and the info keep the offscreen format.
    targets.count = target == PassTarget2D::LitScene ? 4 : 2;
    for (std::size_t index = 0; index < targets.count; ++index) {
        targets.colors[index] = {.format = index < 2 ? layout.color : offscreen, .blend = blendState(mode)};
    }

    return targets;
}

// Every input of the layout reads the vertex attribute of the program that has its name, wherever the compiler placed it.
graphics::GpuObject<gpu::Device::Pipeline> RendererState2D::makePipeline(const graphics::Shader& package, std::string_view programName, gpu::Device::Program made, Program2D program, std::uint8_t blend, PassTarget2D target, const PassLayout2D& passLayout, std::uint8_t features) {
    const Layout layout = describeLayout(program, features);
    const Targets targets = describeTargets(blend, target, passLayout, writesPremultiplied(program, features));
    std::array<gpu::Device::VertexAttribute, gpu::Device::kMaxAttributes> attributes{};
    std::size_t count = 0;
    for (const std::span<const Input> group : layout.inputs) {
        for (const Input& input : group) {
            const std::optional<int> location = package.findAttribute(device, programName, input.name);
            if (!location) {
                throw std::invalid_argument(std::format("The program \"{}/{}\" has no vertex input \"{}\". Compile it again with the shader library of this engine.", package.getName(), programName, input.name));
            }

            attributes[count++] = {.location = *location, .buffer = input.buffer, .offset = input.offset, .format = input.format};
        }
    }

    const bool swapchain = target == PassTarget2D::Swapchain || target == PassTarget2D::TransparentSwapchain;
    const std::string label = std::format("{}/{}", package.getName(), programName);
    return device.makePipeline({
        .program = made,
        .buffers = std::span(layout.buffers.data(), layout.bufferCount),
        .attributes = std::span(attributes.data(), count),
        .primitive = layout.primitive,
        .indexType = layout.indexType,
        .colors = std::span(targets.colors.data(), targets.count),
        .sampleCount = passLayout.samples,
        .swapchain = swapchain,
        .label = label,
    });
}

void RendererState2D::loadPrograms() {
    packages.clear();
    for (const auto bytes : kPackages) {
        graphics::Shader package = graphics::Shader::parse(bytes());
        package.prepare(device);
        packages.push_back(std::move(package));
    }
}

// The box programs name a variant for each set of their features, the batches one for each number of textures, the image blends and the backdrops of groups one with the color matrix of a filter and one without, the sprites, the meshes and the shapes two more for the draws outside every fade and the plain glyphs one, the composites one for each set of their steps, the filter one for each of its steps, the lights one for those that shine from a place and one for directional ones, and every other program has one.
std::string_view RendererState2D::getProgramName(Program2D program, PassTarget2D target, std::uint8_t features) {
    const bool lit = isLitPass(target);
    const std::size_t outputs = lit ? (target == PassTarget2D::LitScene ? 1U : 2U) : 0U;
    if (program == Program2D::Box) {
        return kBoxVariants[outputs * 16U + (features & 15U)];
    }

    if (program == Program2D::BoxShadow) {
        return kBoxShadowVariants[outputs * 2U + ((features & BoxInstance2D::kShapeFeature) != 0 ? 1U : 0U)];
    }

    if (program == Program2D::Batch) {
        return kBatchVariants[outputs * kBatchVariants.size() / 3 + features];
    }

    if ((features & BlendDraw2D::kFilteredFeature) != 0 && program == Program2D::ImageBlend) {
        return kFilteredBlendVariants[outputs];
    }

    if ((features & BlendDraw2D::kFilteredFeature) != 0 && program == Program2D::Backdrop) {
        return "backdrop_filtered";
    }

    if ((features & GlassDraw2D::kPolygonFeature) != 0 && program == Program2D::Glass) {
        return "glass_mesh";
    }

    if (program == Program2D::Composite || program == Program2D::LitComposite) {
        const auto variant = std::ranges::find(kCompositeVariants, features, &CompositeVariant::features);
        const std::string_view name = variant == kCompositeVariants.end() ? std::string_view{} : (program == Program2D::Composite ? variant->program : variant->lighting);
        if (name.empty()) {
            throw std::logic_error("The composite has no program for these steps.");
        }

        return name;
    }

    if (features != 0 && program == Program2D::Filter) {
        return kFilterVariants.at(features);
    }

    if (const auto directional = std::ranges::find(kDirectionalVariants, program, &DirectionalVariant::first); features == kDirectionalFeature && directional != kDirectionalVariants.end()) {
        return directional->second;
    }

    if (isSmall(program, features)) {
        if (lit) {
            throw std::logic_error("The programs of draws outside every fade have no version for lit canvases.");
        }

        if (program == Program2D::PlainText) {
            return "text_plain_direct";
        }

        const auto& [direct, solid] = kFastVariants[program == Program2D::Sprite ? 0U : (program == Program2D::Mesh ? 1U : 2U)];
        return features == kSolidFeature ? solid : direct;
    }

    const ProgramSource& source = kPrograms[static_cast<std::size_t>(program)];
    if (lit && source.lit.empty()) {
        throw std::logic_error("The program has no version for lit canvases.");
    }

    return std::array{source.program, source.lit, source.litColors}[outputs];
}

std::uint8_t RendererState2D::getBatchFeatures(std::size_t textures) noexcept {
    if (textures <= 2) {
        return 2;
    }

    return textures <= 4 ? 1 : 0;
}

const graphics::Shader::Program& RendererState2D::getProgram(Program2D program, PassTarget2D target, std::uint8_t features) {
    const ProgramSource& source = kPrograms[static_cast<std::size_t>(program)];
    return packages[source.package].getProgram(device, getProgramName(program, target, features));
}

gpu::Device::Pipeline RendererState2D::getPipeline(Program2D program, std::uint8_t blend, PassTarget2D target, const PassLayout2D& layout, std::uint8_t features) {
    const std::uint64_t key = pipelineKey(program, blend, target, layout, features);
    if (const auto found = pipelines.find(key); found != pipelines.end()) {
        return found->second.get();
    }

    // The variants of a batch come together, so a batch that gains a texture while the app plays finds its pipeline made.
    if (program == Program2D::Batch) {
        for (std::uint8_t variant = 0; variant < kBatchVariants.size() / 3; ++variant) {
            addPipeline(program, blend, target, layout, variant);
        }

        return pipelines.at(key).get();
    }

    return addPipeline(program, blend, target, layout, features);
}

gpu::Device::Pipeline RendererState2D::addPipeline(Program2D program, std::uint8_t blend, PassTarget2D target, const PassLayout2D& layout, std::uint8_t features) {
    const ProgramSource& source = kPrograms[static_cast<std::size_t>(program)];
    const graphics::Shader::Program& made = getProgram(program, target, features);
    graphics::GpuObject<gpu::Device::Pipeline> created = makePipeline(packages[source.package], getProgramName(program, target, features), made.program.get(), program, blend, target, layout, features);
    return pipelines.insert_or_assign(pipelineKey(program, blend, target, layout, features), std::move(created)).first->second.get();
}

// The variants of a material follow `Material2D::kVariants`: a kind of draw, each also lit.
std::size_t RendererState2D::materialVariant(Program2D program, PassTarget2D target) {
    const std::size_t lit = isLitPass(target) ? 1U : 0U;
    switch (program) {
    case Program2D::Sprite:
        return lit;
    case Program2D::Text:
    case Program2D::PlainText:
        return 4 + lit;
    case Program2D::Mesh:
        return 6 + lit;
    case Program2D::Shape:
        return 8 + lit;
    case Program2D::Glass:
        return 8;
    case Program2D::Batch:
        return 2 + lit;
    case Program2D::ImageBlend:
    case Program2D::Backdrop:
    case Program2D::Composite:
    case Program2D::LitComposite:
    case Program2D::Light:
    case Program2D::ShadowedLight:
    case Program2D::UniformLight:
    case Program2D::ShadowedUniformLight:
    case Program2D::Metaball:
    case Program2D::Recolor:
    case Program2D::Filter:
    case Program2D::ProgressiveBlur:
    case Program2D::MappedBlur:
    case Program2D::Effect:
    case Program2D::GradientText:
    case Program2D::Box:
    case Program2D::BoxShadow:
    case Program2D::DistanceField:
    case Program2D::ShadowedDistanceField:
        break;
    }

    throw std::logic_error("Materials only replace the sprite, batch, text, mesh, shape and glass programs.");
}

const graphics::Shader::Program& RendererState2D::getMaterialProgram(MaterialResource2D& material, Program2D program, PassTarget2D target) {
    const graphics::Shader& shader = material.shader;
    const graphics::Shader::Program& made = shader.getProgram(device, material.getProgram(materialVariant(program, target)));

    // The renderer fills the blocks of the shader library itself, so a shader compiled with another version of the library cannot draw.
    const bool lit = isLitPass(target);
    if (made.blockSizes[kVertexBlock] != kVertexBlockSize || made.blockSizes[kDrawBlock] != kDrawBlockSize || (lit && made.blockSizes[kLitBlock] != kLitBlockSize)) {
        throw std::invalid_argument(std::format("The shader \"{}\" was compiled with another version of the shader library. Run the app with \"haylen app run\", which compiles its shaders again.", shader.getName()));
    }

    return made;
}

gpu::Device::Pipeline RendererState2D::getMaterialPipeline(MaterialResource2D& material, Program2D program, std::uint8_t blend, PassTarget2D target, const PassLayout2D& layout) {
    const graphics::Shader& shader = material.shader;
    const std::uint64_t key = pipelineKey(program, blend, target, layout);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); found.isValid()) {
        return found;
    }

    const std::string& programName = material.getProgram(materialVariant(program, target));
    const graphics::Shader::Program& made = getMaterialProgram(material, program, target);
    return shader.keepPipeline(key, makePipeline(shader, programName, made.program.get(), program, blend, target, layout));
}

// The buffer it grows from goes to the graveyard of the device, since the frames in flight may still read it. It keeps its size until the device made the new one, so a frame that asked for more than the device has leaves the next frames a buffer that holds what its size says.
void RendererState2D::ensureBuffer(graphics::GpuObject<gpu::Device::Buffer>& buffer, std::size_t& capacity, std::size_t needed, std::size_t elementSize, bool isIndexBuffer) {
    if (needed <= capacity) {
        return;
    }

    const std::size_t grown = std::max<std::size_t>(needed + needed / 2, 1024);
    buffer = device.makeBuffer({.size = grown * elementSize, .usage = {.vertex = !isIndexBuffer, .index = isIndexBuffer}, .update = gpu::Device::BufferUpdate::Stream, .label = isIndexBuffer ? "haylen-index-buffer" : "haylen-vertex-buffer"});
    bufferBytes += (grown - capacity) * elementSize;
    buffersTracked.setBytes(bufferBytes);
    capacity = grown;
}

} // namespace haylen::graphics2d
