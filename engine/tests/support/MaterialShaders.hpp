#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace haylen::test {

// The shaders of apps that the tests of shaders, materials and tone mappings compile, the way apps compile theirs.
class MaterialShaders final {
  public:
    // A material with uniform blocks of every kind of member, floats and integers in blocks of their own, a texture of its own, and properties that describe some of them for inspectors.
    // clang-format off
    static constexpr const char* kTintSource = R"(@include haylen/material.glsl

@fs tint_fs
@include_block haylen_fragment
@property tint color group="Tint look"
@property strength range=0,2.5 unit=x group="Tint look"
@property steps options=one,two,three
@property mask_texture group=Masks
layout(binding=1) uniform tint_params {
    vec4 tint;
    float strength;
    vec2 offset;
    mat4 transform;
    vec4 palette[3];
};
layout(binding=2) uniform tint_extra {
    vec3 glow;
    float weights[3];
};
layout(binding=3) uniform tint_counts {
    int steps;
};
layout(binding=1) uniform texture2D mask_texture;
layout(binding=1) uniform sampler mask_sampler;

void main() {
    vec4 base = haylen_base(uv + offset);
    float mask = texture(sampler2D(mask_texture, mask_sampler), uv).r;
    vec4 moved = transform * vec4(base.rgb, 1.0);
    haylen_output(vec4(mix(base.rgb, moved.rgb * tint.rgb + glow * weights[steps] + palette[steps].rgb, strength * mask), base.a));
}
@end

@program tint haylen_vs tint_fs
)";
    // clang-format on

    // A material that never samples its texture, so its sprite sampler pairs with no texture in any program.
    // clang-format off
    static constexpr const char* kGlowSource = R"(@include haylen/material.glsl

@fs glow_fs
@include_block haylen_fragment
layout(binding=1) uniform glow_params {
    vec4 glow;
};

void main() {
    haylen_output(glow * color);
}
@end

@program glow haylen_vs glow_fs
)";
    // clang-format on

    // A material that samples a cube texture of its own in the direction of its texture coordinates.
    // clang-format off
    static constexpr const char* kSkySource = R"(@include haylen/material.glsl

@fs sky_fs
@include_block haylen_fragment
layout(binding=1) uniform textureCube sky_texture;
layout(binding=1) uniform sampler sky_sampler;

void main() {
    vec3 direction = vec3(uv * 2.0 - 1.0, 1.0);
    haylen_output(texture(samplerCube(sky_texture, sky_sampler), direction) * color);
}
@end

@program sky haylen_vs sky_fs
)";
    // clang-format on

    // A material whose shader reads the samples of a multisampled texture, which no material binds.
    // clang-format off
    static constexpr const char* kSamplesSource = R"(@include haylen/material.glsl

@fs samples_fs
@include_block haylen_fragment
@sampler_type samples_sampler nonfiltering
layout(binding=1) uniform texture2DMS view_samples;
layout(binding=1) uniform sampler samples_sampler;

void main() {
    haylen_output(texelFetch(sampler2DMS(view_samples, samples_sampler), ivec2(gl_FragCoord.xy), 0) * color);
}
@end

@program samples haylen_vs samples_fs
)";
    // clang-format on

    // A material that darkens what lies behind the depth of a render target, through a texture of the sample type depth.
    // clang-format off
    static constexpr const char* kFogSource = R"(@include haylen/material.glsl

@fs fog_fs
@include_block haylen_fragment
@sample_type scene_depth depth
layout(binding=1) uniform texture2D scene_depth;
layout(binding=1) uniform samplerShadow scene_sampler;

void main() {
    float behind = texture(sampler2DShadow(scene_depth, scene_sampler), vec3(uv, 0.5));
    haylen_output(color * behind);
}
@end

@program fog haylen_vs fog_fs
)";
    // clang-format on

    [[nodiscard]] static std::vector<std::uint8_t> compile(const std::string& name, const char* source);

    // The compiled package as a former version of the shader library would have compiled it, whose block of the library of the name holds more bytes in every program.
    [[nodiscard]] static std::vector<std::uint8_t> withGrownLibraryBlock(const std::vector<std::uint8_t>& package, const std::string& block, std::uint32_t bytes);
    [[nodiscard]] static const std::vector<std::uint8_t>& tint();

    // The tone mapping of 3D of the test data, `shaders/soft-tone.glsl`, which takes each channel of light x to 1 - exp(-x times the first of the tone settings of the camera).
    [[nodiscard]] static const std::vector<std::uint8_t>& softTone();

    // The raw shader of 3D of the test data, `shaders/raw-pattern.glsl`, whose vertices move along x by the uniform `test_push` and whose color is the uniform `test_tint` times the texture `test_texture`, drawn with the normal of its mesh.
    [[nodiscard]] static const std::vector<std::uint8_t>& rawPattern();

    // The post material of 3D of the test data, `shaders/post-scanlines.glsl`, which darkens every other row of pixels by the uniform `strength` and multiplies the image by the uniform `tint` and the texture `pattern`.
    [[nodiscard]] static const std::vector<std::uint8_t>& postScanlines();
};

} // namespace haylen::test
