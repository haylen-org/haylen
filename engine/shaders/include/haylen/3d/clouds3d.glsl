// The flat layers of clouds of the atmosphere of 3D, which the sky of a view, the bake of an environment and the shadow of a layer read alike. A layer is a shell around the planet at its height, whose clouds come from a tile of noise that repeats: its red holds the shapes of 16 clouds along each side, spread evenly from 0 to 1, so the share of the sky that a layer covers is the share that its coverage names, and its green holds the finer puffs of their edges, whose mean is a half.
@include haylen/3d/air3d.glsl

// The thickness of the clouds of a layer, which binds nothing. The programs of the tile and of the shadow share it with the sky.
@block haylen_cloud_shape3d
// How far above the least shape that shows a cloud reaches its whole thickness, how many times the puffs repeat across the tile, and how far they move the edge of a cloud.
const float kCloudEdge = 0.35;
const float kCloudPuffs = 11.0;
const float kCloudFray = 0.16;

// How fast the light that goes on in about its direction fades with the thickness of a cloud, and how fast the light that scattered many times does.
const float kCloudPass = 0.35;
const float kCloudBack = 0.1125;

// The meters from the eye over which the clouds with a body give way to the flat form of their layer.
const float kCloudNear = 20000.0;
const float kCloudFar = 30000.0;

// The thickness of a cloud from 0 to 1 for a shape, its puffs and the coverage of its layer.
float haylen_cloud_thickness(float shape, float puffs, float coverage) {
    return clamp((shape + (puffs - 0.5) * kCloudFray - 1.0 + coverage) / kCloudEdge, 0.0, 1.0) * step(1e-4, coverage);
}

// Mixes two shapes that are spread evenly from 0 to 1 by the share of the second one, from 0 to a half, into one that is spread evenly too, so the mix covers what each of them covers.
float haylen_cloud_mix(float first, float second, float share) {
    float least = max(share, 1e-3);
    float sum = mix(first, second, least);
    float low = min(sum, 1.0 - sum);
    float even = low < least ? low * low / (2.0 * least * (1.0 - least)) : (low - 0.5 * least) / (1.0 - least);
    return sum < 0.5 ? even : 1.0 - even;
}
@end

// The clouds of the sky, which a program pastes after the blocks `haylen_media3d`, `haylen_air3d` and `haylen_cloud_shape3d`.
@block haylen_clouds3d
// The five vectors of the air, as `haylen_air` reads them. The eye: its height over the sea level, the count of the layers and how many texels of the tile lie along its side. For the sun and the moon: the direction toward the body with the angle from the middle of its disk to its edge, and its light above the air in the units of the sky that the program shows. For each layer, the farthest from the eye first: the place of the eye on its tile, 1 over the meters of the tile and its height, then its coverage, its thickness, the mean thickness of its clouds from 0 to 1 and the share of the light of the bodies that the layers above let through, then its color in linear light.
layout(binding=4) uniform haylen_clouds3d_params {
    vec4 cloud_gas;
    vec4 cloud_haze;
    vec4 cloud_haze_extinction;
    vec4 cloud_ozone;
    vec4 cloud_ground;
    vec4 cloud_eye;
    vec4 cloud_toward[2];
    vec4 cloud_light[2];
    vec4 cloud_place[2];
    vec4 cloud_shape[2];
    vec4 cloud_color[2];
};
layout(binding=2) uniform texture2D cloud_tile;
layout(binding=2) uniform sampler cloud_tile_sampler;
layout(binding=3) uniform texture2D cloud_through_table;
layout(binding=3) uniform sampler cloud_through_sampler;
layout(binding=4) uniform texture2D cloud_scattered_table;
layout(binding=4) uniform sampler cloud_scattered_sampler;

// The meters over which a layer fades as the eye passes through it, since it has no thickness of its own to stand in.
const float kCloudPassage = 50.0;

vec3 haylen_cloud_through(HaylenAir air, float height, float climb) {
    return textureLod(sampler2D(cloud_through_table, cloud_through_sampler), haylen_air_texel(haylen_air_through_place(air, height, climb), vec2(256.0, 64.0)), 0.0).rgb;
}

// The meters that a ray runs from the eye to the shell of a layer. A ray from below meets it on its way out, and one from above on its way in, where one that passes over the shell takes the distance at which it comes the closest, so its place on the tile keeps its slopes at the edge of what the shell covers.
float haylen_cloud_meters(HaylenAir air, float height, float climb) {
    float eye = cloud_eye.x;
    float along = (air.radius + eye) * climb;
    float apart = (height - eye) * (2.0 * air.radius + eye + height);
    float root = sqrt(max(along * along + apart, 0.0));
    if (apart >= 0.0) {
        return along > 0.0 ? apart / max(root + along, 1.0) : root - along;
    }
    return -apart / max(root + abs(along), 1.0);
}

// The share of each color that the air lets through between the eye and a point of its ray, in four steps.
vec3 haylen_cloud_air(HaylenAir air, float climb, float meters) {
    vec3 fade = vec3(0.0);
    for (int index = 0; index < 4; ++index) {
        vec3 gas;
        vec3 haze;
        vec3 extinction;
        haylen_air_media(air, haylen_air_height(air, cloud_eye.x, climb, (float(index) + 0.5) * 0.25 * meters), gas, haze, extinction);
        fade += extinction;
    }
    return exp(-fade * 0.25 * meters);
}

// The shape of a layer at a place of its tile. Far from the eye a second look at the tile, turned and larger by a number that no count of tiles meets, joins the first one, so the tiles never show as a grid from above or toward the horizon, while the clouds near the eye stay those whose shadow lies on the ground.
float haylen_cloud_shape(vec2 place, vec2 across, vec2 down, float farther) {
    const mat2 kTurned = mat2(0.4977, 0.3589, -0.3589, 0.4977);
    float shape = textureGrad(sampler2D(cloud_tile, cloud_tile_sampler), place, across, down).r;
    float second = textureGrad(sampler2D(cloud_tile, cloud_tile_sampler), kTurned * place + vec2(0.27, 0.61), kTurned * across, kTurned * down).r;
    return haylen_cloud_mix(shape, second, 0.5 * farther);
}

// The light that a cloud sends to the eye where it covers what lies behind it, for the slant of the ray to the layer, how far the cloud lies and how blurred it shows. A layer is a slab: on the side that the light meets, its thick parts turn the light back, and on the other side they let little of it through, so clouds under a high sun have dark undersides with bright edges, and those over a sun that has set for the ground shine from below. Light that goes on in about its direction makes the rim toward the sun and the moon. The slope of the cloud toward the light gives it its relief, and the light of the whole sky fills it.
vec3 haylen_cloud_light(HaylenAir air, int layer, vec3 direction, float meters, vec2 place, vec2 across, vec2 down, float slant, float farther, float blurred) {
    float height = cloud_place[layer].w;
    float density = cloud_shape[layer].y;
    vec3 gathered = vec3(0.0);
    for (int body = 0; body < 2; ++body) {
        vec3 light = cloud_light[body].rgb;
        if (max(light.r, max(light.g, light.b)) <= 0.0) {
            continue;
        }

        vec3 toward = cloud_toward[body].xyz;
        float cosine = dot(direction, toward);
        float climb = clamp(((air.radius + cloud_eye.x) * toward.y + meters * cosine) / (air.radius + height), -1.0, 1.0);
        float above = smoothstep(-0.05, 0.05, climb);
        float steep = max(abs(climb), 0.2);
        float shape = haylen_cloud_shape(place + toward.xz * (0.005 / steep), across, down, farther);
        float deep = density * mix(haylen_cloud_thickness(shape, 0.5, cloud_shape[layer].x), cloud_shape[layer].z, blurred);

        vec3 arriving = light * haylen_cloud_through(air, height, climb) * haylen_air_visible(air, height, climb, cloud_toward[body].w) * mix(1.0, cloud_shape[layer].w, above);
        float phase = haylen_media_phases(cosine, vec3(0.8, -0.2, 0.3));
        float passing = 1.0 / (1.0 + kCloudBack * deep);
        float onward = phase * exp(-kCloudPass * deep / steep) + steep * 0.318309886 * passing;
        float back = phase * steep / (steep + slant) + steep * 0.318309886 * (1.0 - passing);
        float lit = height > cloud_eye.x ? 1.0 - above : above;
        gathered += arriving * mix(onward, back, lit);

        vec3 around = textureLod(sampler2D(cloud_scattered_table, cloud_scattered_sampler), haylen_air_texel(haylen_air_scattered_place(air, height, climb), vec2(32.0)), 0.0).rgb;
        gathered += light * around * (0.5 + 0.5 * passing);
    }
    return gathered * cloud_color[layer].rgb;
}

// Lays the layers of clouds in front of the light of the sky in a direction, and dims the share of what lies behind them that shows, such as the stars, the sun and the moon. The air in front of a cloud keeps its light, so far clouds melt into the sky before they reach the horizon.
void haylen_lay_clouds(vec3 direction, inout vec3 light, inout float through) {
    HaylenAir air = haylen_air(cloud_gas, cloud_haze, cloud_haze_extinction, cloud_ozone, cloud_ground);
    float eye = cloud_eye.x;
    float meters[2];
    vec2 place[2];
    vec2 across[2];
    vec2 down[2];
    for (int layer = 0; layer < 2; ++layer) {
        meters[layer] = haylen_cloud_meters(air, cloud_place[layer].w, direction.y);
        vec2 away = direction.xz * meters[layer] * cloud_place[layer].z;
        place[layer] = cloud_place[layer].xy + away;
        across[layer] = dFdx(away);
        down[layer] = dFdy(away);
    }

    vec3 sky = light;
    bool grounded = haylen_air_to_ground(air, eye, direction.y) >= 0.0;
    vec3 whole = grounded ? vec3(0.0) : haylen_cloud_through(air, min(eye, air.top), direction.y);
    float closest = (air.radius + eye) * sqrt(max(1.0 - direction.y * direction.y, 0.0));
    for (int layer = 0; layer < 2; ++layer) {
        float height = cloud_place[layer].w;
        bool met = height > eye ? !grounded : direction.y < 0.0 && closest < air.radius + height;
        if (float(layer) >= cloud_eye.y || !met) {
            continue;
        }

        // Clouds smaller than a few pixels show as their mean: the share of the sky that they cover at their mean thickness. What each cloud hides passes into that mean, so the open sky between them stays open on the way.
        float widest = max(length(across[layer]), length(down[layer])) * cloud_eye.z;
        float narrowest = min(length(across[layer]), length(down[layer])) * cloud_eye.z;
        float blurred = smoothstep(3.0, 6.0, log2(max(max(narrowest, widest * 0.125), 1e-3)));
        float farther = smoothstep(1.0, 2.0, meters[layer] * cloud_place[layer].z);

        float shape = haylen_cloud_shape(place[layer], across[layer], down[layer], farther);
        float puffs = textureGrad(sampler2D(cloud_tile, cloud_tile_sampler), place[layer] * kCloudPuffs, across[layer] * kCloudPuffs, down[layer] * kCloudPuffs).g;
        float slant = max(abs(haylen_air_climb(air, eye, direction.y, meters[layer], height)), 0.1);
        float deep = cloud_shape[layer].y / slant;
        float apart = 1.0 - exp(-deep * haylen_cloud_thickness(shape, puffs, cloud_shape[layer].x));
        float even = cloud_shape[layer].x * (1.0 - exp(-deep * cloud_shape[layer].z));
        float hidden = mix(apart, even, blurred) * clamp(abs(height - eye) / kCloudPassage, 0.0, 1.0);
        hidden *= mix(1.0, smoothstep(kCloudNear, kCloudFar, meters[layer]), cloud_color[layer].w);
        if (hidden <= 0.0) {
            continue;
        }

        vec3 front = haylen_cloud_air(air, direction.y, meters[layer]);
        vec3 share = clamp((1.0 - front) / max(1.0 - whole, vec3(1e-4)), 0.0, 1.0);
        vec3 cloud = haylen_cloud_light(air, layer, direction, meters[layer], place[layer], across[layer], down[layer], slant, farther, blurred);
        light = mix(light, sky * share + front * cloud, hidden);
        through *= 1.0 - hidden;
    }
}
@end
