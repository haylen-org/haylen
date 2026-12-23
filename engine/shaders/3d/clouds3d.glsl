// The images of the layers of clouds of 3D, which each draw through a triangle that covers them: `clouds3d_tile` draws the tile of noise that every layer reads, once, and `clouds3d_shadow` the share of the light of the sun and the moon that a layer lets through over its tile, which is the cookie that lays its shadow on the world and draws again only when the shape of the layer changes.
@include haylen/screen.glsl
@include haylen/noise.glsl
@include haylen/3d/clouds3d.glsl

@fs clouds3d_tile_fs
@include_block haylen_noise
in vec2 uv;
out vec4 frag_tile;

// The spread of the noise of the shapes around 0 over 1.7, which takes it to an even spread from 0 to 1 through a logistic curve, and the mean of the puffs.
const float kSpread = 0.10617;
const float kPuffs = 0.5706;

void main() {
    float shape = haylen_fractal2d(uv * 16.0, ivec2(16), 6, 0.55, 1);
    float puffs = 0.0;
    float strength = 0.57;
    int cells = 32;
    for (int octave = 0; octave < 3; ++octave) {
        puffs += strength * (1.0 - haylen_cells2d(uv * float(cells), ivec2(cells), 1.0, octave + 2).x);
        strength *= 0.5;
        cells *= 2;
    }
    frag_tile = vec4(1.0 / (1.0 + exp(-shape / kSpread)), clamp(puffs - kPuffs + 0.5, 0.0, 1.0), 0.0, 1.0);
}
@end

@fs clouds3d_shadow_fs
@include_block haylen_cloud_shape3d
// The coverage of the layer, its thickness and how much of the light it may take away.
layout(binding=0) uniform clouds3d_shadow_params {
    vec4 cloud_layer;
};
layout(binding=0) uniform texture2D cloud_tile;
layout(binding=0) uniform sampler cloud_tile_sampler;
in vec2 uv;
out vec4 frag_share;

void main() {
    float shape = textureLod(sampler2D(cloud_tile, cloud_tile_sampler), uv, 0.0).r;
    float share = exp(-kCloudPass * cloud_layer.y * haylen_cloud_thickness(shape, 0.5, cloud_layer.x));
    frag_share = vec4(vec3(1.0 - cloud_layer.z * (1.0 - share)), 1.0);
}
@end

@program clouds3d_tile screen_vs clouds3d_tile_fs
@program clouds3d_shadow screen_vs clouds3d_shadow_fs
