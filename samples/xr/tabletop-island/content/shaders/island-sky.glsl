// The sky around the terrace and the sea far below it, painted in the colors of the hour: a gradient, soft clouds that lie over the horizon, stars at night and a sea that takes the color of the sky.
@include haylen/3d/skydome3d.glsl
@include library/fields.glsl

@block surface_vertex
@include_block haylen_skydome3d_vertex

void haylen_vertex(inout HaylenVertex v) {
    haylen_skydome(v);
}
@end

@block surface_fragment
@include_block haylen_skydome3d_fragment
@include_block island_noise

// The colors in linear light. The alpha of the zenith is the share of the stars that show, and the alpha of the clouds how much of the sky they cover.
layout(binding=6) uniform island_sky {
    vec4 sky_zenith;
    vec4 sky_horizon;
    vec4 sky_sea;
    vec4 sky_clouds;
};

float stars(vec3 direction, float time) {
    vec2 point = vec2(atan(direction.z, direction.x) * 22.0, asin(clamp(direction.y, -1.0, 1.0)) * 26.0);
    vec2 cell = floor(point);
    float seed = noise_hash(cell + 19.0);
    vec2 offset = fract(point) - vec2(0.3) - 0.4 * vec2(noise_hash(cell + 3.0), noise_hash(cell + 11.0));
    float reach = length(offset);
    float size = 0.05 + 0.05 * fract(seed * 17.0);
    return step(0.70, seed) * (1.0 - smoothstep(size, size + max(fwidth(point.y), 0.01), reach)) * (0.75 + 0.25 * sin(time * 1.3 + seed * 40.0));
}

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    vec3 direction = haylen_sky_direction(f);
    float height = max(direction.y, 0.0);
    vec3 color = mix(sky_horizon.rgb, sky_zenith.rgb, pow(height, 0.6));
    color += vec3(1.1, 1.15, 1.3) * stars(direction, f.time) * smoothstep(0.03, 0.2, direction.y) * sky_zenith.a;

    float around = atan(direction.z, direction.x);
    float bank = island_noise(vec2(around * 3.0 + f.time * 0.004, 1.0)) * 0.6 + island_noise(vec2(around * 9.0 - f.time * 0.006, 5.0)) * 0.3 + island_noise(vec2(around * 27.0, 9.0)) * 0.1;
    float billow = abs(island_noise(vec2(around * 21.0 + f.time * 0.003, 13.0))) * 0.02;
    float top = (0.17 * smoothstep(-0.25, 0.75, bank) + billow) * sky_clouds.a * 1.4 - 0.012;
    float cloud = smoothstep(top + 0.006, top - 0.010, direction.y) * smoothstep(0.004, 0.03, direction.y);
    color = mix(color, sky_clouds.rgb, cloud * 0.8);

    // The sea begins at the horizon with a soft line and darkens toward the terrace, with long bands of swell.
    float below = max(-direction.y, 0.0);
    float bands = island_noise(vec2(direction.x, direction.z) / max(below, 0.02) * 0.8 + f.time * 0.03);
    vec3 sea = mix(mix(sky_horizon.rgb, sky_sea.rgb, 0.45), sky_sea.rgb, smoothstep(0.0, 0.25, below)) * (1.0 + 0.05 * smoothstep(0.1, 0.4, bands) * smoothstep(0.02, 0.15, below));
    color = mix(color, sea, smoothstep(0.0, 0.004, below));
    s.base_color = color;
}
@end
