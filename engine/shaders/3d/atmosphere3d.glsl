// The tables of the air of the atmosphere of 3D, which each draw through a triangle that covers them: `atmosphere3d_through` draws the light that the air lets through from each height along each direction, `atmosphere3d_scattered` the light that it scatters more than once at each height for each height of the sun, and `atmosphere3d_sky` the whole sky around an eye under up to two lights. The first two change only with the air. The table of the sky holds light divided by the scale that the engine picks for its lights, so the sky of a sun of a hundred thousand lux and the sky of a moon both fit half floats.
@include haylen/screen.glsl
@include haylen/3d/air3d.glsl

@block atmosphere3d_air
// The five vectors of the air, as `haylen_air` of `haylen/3d/air3d.glsl` reads them.
layout(binding=0) uniform atmosphere3d_air_params {
    vec4 air_gas;
    vec4 air_haze;
    vec4 air_haze_extinction;
    vec4 air_ozone;
    vec4 air_ground;
};

@include_block haylen_media3d
@include_block haylen_air3d

HaylenAir read_air() {
    return haylen_air(air_gas, air_haze, air_haze_extinction, air_ozone, air_ground);
}
@end

@fs atmosphere3d_through_fs
@include_block atmosphere3d_air
in vec2 uv;
out vec4 frag_through;

const vec2 kSize = vec2(256.0, 64.0);
const int kSteps = 40;

void main() {
    HaylenAir air = read_air();
    vec2 ray = haylen_air_through_ray(air, (uv * kSize - 0.5) / (kSize - 1.0));
    float meters = haylen_air_to_top(air, ray.x, ray.y) / float(kSteps);
    vec3 fade = vec3(0.0);
    for (int index = 0; index < kSteps; ++index) {
        vec3 gas;
        vec3 haze;
        vec3 extinction;
        haylen_air_media(air, haylen_air_height(air, ray.x, ray.y, (float(index) + 0.5) * meters), gas, haze, extinction);
        fade += extinction * meters;
    }
    frag_through = vec4(exp(-fade), 1.0);
}
@end

@fs atmosphere3d_scattered_fs
@include_block atmosphere3d_air
layout(binding=0) uniform texture2D through_table;
layout(binding=0) uniform sampler through_sampler;
in vec2 uv;
out vec4 frag_scattered;

const vec2 kSize = vec2(32.0, 32.0);
const int kSide = 8;
const int kSteps = 20;

// Follows a ray to each of 64 directions around the point and adds the light that arrives after one more scattering, which every later scattering repeats at a smaller share, so the sum of them all is one division.
void main() {
    HaylenAir air = read_air();
    vec2 place = (uv * kSize - 0.5) / (kSize - 1.0);
    float height = clamp(place.y * air.top, 1.0, air.top - 1.0);
    float climb = place.x * 2.0 - 1.0;
    vec3 toward = vec3(sqrt(max(1.0 - climb * climb, 0.0)), climb, 0.0);
    vec3 once = vec3(0.0);
    vec3 again = vec3(0.0);
    for (int ray = 0; ray < kSide * kSide; ++ray) {
        float turn = 6.28318531 * (float(ray % kSide) + 0.5) / float(kSide);
        float rising = 1.0 - 2.0 * (float(ray / kSide) + 0.5) / float(kSide);
        float across = sqrt(max(1.0 - rising * rising, 0.0));
        vec3 direction = vec3(across * cos(turn), rising, across * sin(turn));

        float ground = haylen_air_to_ground(air, height, rising);
        float meters = (ground >= 0.0 ? ground : haylen_air_to_top(air, height, rising)) / float(kSteps);
        vec3 gathered = vec3(0.0);
        vec3 spread = vec3(0.0);
        vec3 through = vec3(1.0);
        vec3 spread_through = vec3(1.0);
        for (int index = 0; index < kSteps; ++index) {
            float along = (float(index) + 0.5) * meters;
            float reached = haylen_air_height(air, height, rising, along);
            float light_climb = clamp(((air.radius + height) * climb + along * dot(direction, toward)) / (air.radius + reached), -1.0, 1.0);
            vec3 gas;
            vec3 haze;
            vec3 extinction;
            haylen_air_media(air, reached, gas, haze, extinction);
            vec3 light = textureLod(sampler2D(through_table, through_sampler), haylen_air_texel(haylen_air_through_place(air, reached, light_climb), vec2(256.0, 64.0)), 0.0).rgb * haylen_air_visible(air, reached, light_climb, 0.005);
            haylen_media_step(gathered, through, light * (gas + haze) * 0.0795774715, extinction, meters);
            haylen_media_step(spread, spread_through, gas + haze, extinction, meters);
        }

        if (ground >= 0.0) {
            float light_climb = clamp(((air.radius + height) * climb + ground * dot(direction, toward)) / air.radius, -1.0, 1.0);
            vec3 light = textureLod(sampler2D(through_table, through_sampler), haylen_air_texel(haylen_air_through_place(air, 0.0, light_climb), vec2(256.0, 64.0)), 0.0).rgb;
            gathered += through * light * max(light_climb, 0.0) * air.ground * 0.318309886;
        }

        once += gathered;
        again += spread;
    }

    float rays = float(kSide * kSide);
    frag_scattered = vec4((once / rays) / (1.0 - min(again / rays, vec3(0.99))), 1.0);
}
@end

@fs atmosphere3d_sky_fs
@include_block atmosphere3d_air
// The height of the eye, how far a direction that looks at its horizon climbs in each meter, and the rows of the table, then for each light the direction toward it with the angle from the middle of its disk to its edge, and its light above the air over the scale of the table.
layout(binding=2) uniform atmosphere3d_sky_params {
    vec4 eye;
    vec4 toward[2];
    vec4 light[2];
};
layout(binding=0) uniform texture2D through_table;
layout(binding=0) uniform sampler through_sampler;
layout(binding=1) uniform texture2D scattered_table;
layout(binding=1) uniform sampler scattered_sampler;
in vec2 uv;
out vec4 frag_sky;

const int kSteps = 32;

vec3 read_through(HaylenAir air, float height, float climb) {
    return textureLod(sampler2D(through_table, through_sampler), haylen_air_texel(haylen_air_through_place(air, height, climb), vec2(256.0, 64.0)), 0.0).rgb;
}

void main() {
    HaylenAir air = read_air();
    vec3 direction = haylen_air_sky_direction(uv, eye.y, eye.z);
    float height = eye.x;
    float climb = direction.y;
    float entered = 0.0;
    if (height > air.top) {
        float along = (air.radius + height) * climb;
        float above = (height - air.top) * (2.0 * air.radius + height + air.top);
        entered = above / (sqrt(max(along * along - above, 0.0)) - along);
    }

    if (!haylen_air_enter(air, height, climb)) {
        frag_sky = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    float ground = haylen_air_to_ground(air, height, climb);
    float meters = ground >= 0.0 ? ground : haylen_air_to_top(air, height, climb);
    vec3 gathered = vec3(0.0);
    vec3 through = vec3(1.0);
    for (int index = 0; index < kSteps; ++index) {
        // The steps grow away from the eye, where the air is densest for an eye near the ground.
        float start = float(index) / float(kSteps);
        float end = float(index + 1) / float(kSteps);
        float size = meters * (end * end - start * start);
        float along = meters * 0.5 * (end * end + start * start);
        float reached = haylen_air_height(air, height, climb, along);
        vec3 gas;
        vec3 haze;
        vec3 extinction;
        haylen_air_media(air, reached, gas, haze, extinction);

        vec3 source = vec3(0.0);
        for (int body = 0; body < 2; ++body) {
            float cosine = dot(direction, toward[body].xyz);
            float light_climb = clamp(((air.radius + eye.x) * toward[body].y + (entered + along) * cosine) / (air.radius + reached), -1.0, 1.0);
            vec3 direct = read_through(air, reached, light_climb) * haylen_air_visible(air, reached, light_climb, toward[body].w);
            vec3 scattered = textureLod(sampler2D(scattered_table, scattered_sampler), haylen_air_texel(haylen_air_scattered_place(air, reached, light_climb), vec2(32.0)), 0.0).rgb;
            source += light[body].rgb * (direct * (gas * haylen_air_phase(cosine) + haze * haylen_media_phase(cosine, air.anisotropy)) + scattered * (gas + haze));
        }
        haylen_media_step(gathered, through, source, extinction, size);
    }

    // The ground under the horizon gives back the light that reaches it, the direct light by its angle and the light of the sky from every side.
    if (ground >= 0.0) {
        for (int body = 0; body < 2; ++body) {
            float light_climb = clamp(((air.radius + eye.x) * toward[body].y + (entered + ground) * dot(direction, toward[body].xyz)) / air.radius, -1.0, 1.0);
            vec3 direct = read_through(air, 0.0, light_climb) * haylen_air_visible(air, 0.0, light_climb, toward[body].w) * max(light_climb, 0.0);
            vec3 scattered = textureLod(sampler2D(scattered_table, scattered_sampler), haylen_air_texel(haylen_air_scattered_place(air, 0.0, light_climb), vec2(32.0)), 0.0).rgb;
            gathered += through * light[body].rgb * (direct * 0.318309886 + scattered) * air.ground;
        }
    }
    frag_sky = vec4(gathered, 1.0);
}
@end

@program atmosphere3d_through screen_vs atmosphere3d_through_fs
@program atmosphere3d_scattered screen_vs atmosphere3d_scattered_fs
@program atmosphere3d_sky screen_vs atmosphere3d_sky_fs
