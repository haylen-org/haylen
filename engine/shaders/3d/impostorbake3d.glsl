// The program that turns what a view of a model drew into one view of the images of its impostor, which the surface shader `octahedral3d` reads: the colors with the share of each pixel that the model covers, the normals with the depth, and the occlusion, the roughness and the metallic share. The view draws several samples for each pixel along both sides, and the pixels that the model leaves empty take the values of the surfaces nearest to them, so no filter and no smaller mip level mixes the outline of the model with a color that no surface has.
@include haylen/screen.glsl
@include haylen/tone.glsl
@include haylen/3d/view3d.glsl

@fs impostorbake3d_fs
// The corner of the view in the images and its side, in pixels, with the count of the samples along a side of a pixel. The direction from the middle of the model toward the eye, with 1 over the radius of the sphere that holds the model. The depth where nothing drew. Then the numbers that take a depth to its distance, which `haylen/3d/view3d.glsl` describes.
layout(binding=0) uniform impostorbake3d_params {
    vec4 bake_place;
    vec4 bake_toward;
    vec4 bake_empty;
    vec4 view_size;
    vec4 view_offsets;
    vec4 view_depth;
};

@include_block haylen_encode
@include_block haylen_view3d

@sample_type depth_image depth
@sampler_type nearest nonfiltering
layout(binding=0) uniform texture2D depth_image;
@sample_type surface_image unfilterable_float
layout(binding=1) uniform texture2D surface_image;
@sample_type color_image unfilterable_float
layout(binding=2) uniform texture2D color_image;
@sample_type metallic_image unfilterable_float
layout(binding=3) uniform texture2D metallic_image;
@sample_type occlusion_image unfilterable_float
layout(binding=4) uniform texture2D occlusion_image;
layout(binding=0) uniform sampler nearest;

layout(location=0) out vec4 frag_colors;
layout(location=1) out vec4 frag_normals;
layout(location=2) out vec4 frag_surfaces;

// The rings of eight samples that an empty pixel searches, from the pixels beside it to half of the side of the view.
const int kRings = 10;
const float kEighthTurn = 0.78539816;

// The sums of the samples that a surface covers, with their count.
struct BakedSum {
    vec3 color;
    vec3 normal;
    vec3 values;
    float height;
    float count;
};

// The values of the surfaces lie in the light that the curve of sRGB shows as them. A surface without a value of its own takes a full occlusion factor and no metallic share.
void add_sample(inout BakedSum sum, ivec2 texel) {
    float depth = texelFetch(sampler2D(depth_image, nearest), texel, 0).r;
    if (depth == bake_empty.x) {
        return;
    }

    vec4 surface = texelFetch(sampler2D(surface_image, nearest), texel, 0);
    vec4 color = texelFetch(sampler2D(color_image, nearest), texel, 0);
    vec4 metallic = texelFetch(sampler2D(metallic_image, nearest), texel, 0);
    vec4 occlusion = texelFetch(sampler2D(occlusion_image, nearest), texel, 0);
    float distance = haylen_view_distance(depth, view_size, view_offsets, view_depth);
    sum.color += color.a > 0.0 ? color.rgb / color.a : vec3(0.0);
    sum.normal += haylen_unfold_normal(surface.xy);
    sum.values += vec3(occlusion.a > 0.0 ? haylen_encode_srgb(occlusion.rgb).r : 1.0, surface.z, metallic.a > 0.0 ? haylen_encode_srgb(metallic.rgb).r : 0.0);
    sum.height += 2.0 - distance * bake_toward.w;
    sum.count += 1.0;
}

// The nearest ring that meets surfaces gives the mean of what it meets.
void fill_pixel(inout BakedSum sum, vec2 pixel, float side, int samples) {
    for (int ring = 1; ring <= kRings; ++ring) {
        float reach = exp2(log2(side * 0.5) * float(ring) / float(kRings));
        for (int way = 0; way < 8; ++way) {
            float angle = float(way) * kEighthTurn;
            vec2 place = floor(pixel + 0.5 + vec2(cos(angle), sin(angle)) * reach);
            if (all(greaterThanEqual(place, vec2(0.0))) && all(lessThan(place, vec2(side)))) {
                add_sample(sum, ivec2(place) * samples + samples / 2);
            }
        }

        if (sum.count > 0.0) {
            break;
        }
    }
}

void main() {
    vec2 pixel = floor(gl_FragCoord.xy - bake_place.xy);
    int samples = int(bake_place.w + 0.5);
    BakedSum sum = BakedSum(vec3(0.0), vec3(0.0), vec3(0.0), 0.0, 0.0);
    for (int row = 0; row < samples; ++row) {
        for (int column = 0; column < samples; ++column) {
            add_sample(sum, ivec2(pixel) * samples + ivec2(column, row));
        }
    }

    float coverage = sum.count / float(samples * samples);
    if (sum.count == 0.0) {
        fill_pixel(sum, pixel, bake_place.z, samples);
    }

    float count = max(sum.count, 1.0);
    vec3 normal = dot(sum.normal, sum.normal) > 1e-8 ? normalize(sum.normal) : bake_toward.xyz;
    frag_colors = vec4(sum.color / count, coverage);
    frag_normals = vec4(normal * 0.5 + 0.5, clamp(sum.height / count * 0.5 + 0.5, 0.0, 1.0));
    frag_surfaces = vec4(sum.values / count, 1.0);
}
@end

@program impostorbake3d screen_vs impostorbake3d_fs
