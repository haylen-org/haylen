// The programs of the path traced views of 3D. `pathtrace3d` follows one path of light for each pixel of a range of tiles through the world and adds what it finds to the sums of the pixels, `pathtrace3d_sky` writes the table by which the paths pick directions of a bright sky, `pathtrace3d_smooth` takes the last noise out of a finished image, `pathtrace3d_show` draws the image over the sky of its view, and `pathtrace3d_texture` and `pathtrace3d_layer` copy a texture and a layer of a texture array into the array that the materials of the paths read.
@include haylen/screen.glsl
@include haylen/tone.glsl
@include haylen/3d/brdf3d.glsl
@include haylen/3d/tone3d.glsl
@include haylen/3d/lobes3d.glsl
@include haylen/3d/trace3d.glsl
@include haylen/3d/draw3d.glsl
@include haylen/3d/air3d.glsl
@include haylen/3d/media3d.glsl
@include haylen/3d/pathmaterial3d.glsl
// The header of the lights that `pathtrace3d_show` reads knows views of two eyes, which trace no paths, so no program declares the variant.
@feature stereo HAYLEN_STEREO

@block pathtrace3d_view
// The rays of the pixels, which start at `path_origin` and run along `path_direction`, each with what a pixel to the right and a pixel down adds, the turn of the sky, how its light scales diffuse light and reflections with its last mip level and whether there is one, the size of the image with the first tile and the tiles of a row, the number of the sample with the bounces of a path, the layers of the camera and the root of the tree of the world, and the first record of the lights with their count, whether the camera sees the sky itself, and the count of the ambient and hemisphere lights, which come first.
layout(binding=0) uniform pathtrace3d_params {
    vec4 path_origin;
    vec4 path_origin_across;
    vec4 path_origin_down;
    vec4 path_direction;
    vec4 path_direction_across;
    vec4 path_direction_down;
    vec4 path_sky_turn;
    vec4 path_sky;
    ivec4 path_image;
    ivec4 path_sample;
    ivec4 path_lights;
};

const float kPathPi = 3.14159265;

// The cells along each side of the table of the sky, whose octahedral map gives every cell the same share of the sphere.
const int kPathSkySide = 64;
const int kPathSkyCells = 4096;

layout(binding=0) uniform textureCube path_sky_cube;
layout(binding=0) uniform sampler path_sky_sampler;

// The direction of a place of the table, by the map of Clarberg from the square to the sphere, which keeps areas.
vec3 path_sky_direction(vec2 place) {
    vec2 folded = place * 2.0 - 1.0;
    float inner = 1.0 - (abs(folded.x) + abs(folded.y));
    float radius = 1.0 - abs(inner);
    float turn = radius == 0.0 ? 0.0 : (abs(folded.y) - abs(folded.x)) / radius + 1.0;
    float angle = turn * kPathPi * 0.25;
    float height = (inner < 0.0 ? -1.0 : 1.0) * (1.0 - radius * radius);
    float across = radius * sqrt(max(2.0 - radius * radius, 0.0));
    return vec3((folded.x < 0.0 ? -1.0 : 1.0) * cos(angle) * across, height, (folded.y < 0.0 ? -1.0 : 1.0) * sin(angle) * across);
}

// The light of the sky of the environment that a direction looks along.
vec3 path_environment(vec3 direction, float level) {
    if (path_sky.w < 0.5) {
        return vec3(0.0);
    }
    vec4 turn = path_sky_turn;
    vec3 turned = direction + 2.0 * cross(turn.xyz, cross(turn.xyz, direction) + turn.w * direction);
    return textureLod(samplerCube(path_sky_cube, path_sky_sampler), turned, level).rgb;
}
@end

@cs pathtrace3d_sky_cs
@include_block pathtrace3d_view
layout(local_size_x=1) in;

// The sums of the light of the cells up to each one, four to a vector.
layout(binding=6) buffer pathtrace3d_sky_table {
    vec4 path_sky_sums[];
};

void main() {
    float sum = 0.0;
    vec4 sums = vec4(0.0);
    for (int cell = 0; cell < kPathSkyCells; ++cell) {
        ivec2 corner = ivec2(cell % kPathSkySide, cell / kPathSkySide);
        vec3 light = vec3(0.0);
        for (int part = 0; part < 4; ++part) {
            vec2 share = vec2(float(part % 2), float(part / 2)) * 0.5 + 0.25;
            light += path_environment(path_sky_direction((vec2(corner) + share) / float(kPathSkySide)), 0.0);
        }

        // Every cell keeps a little of the paths, so light that falls between the lookups still arrives.
        sum += max(dot(light, vec3(0.2126, 0.7152, 0.0722)) * 0.25, 0.0) + 1e-6;
        sums[cell % 4] = sum;
        if (cell % 4 == 3) {
            path_sky_sums[cell / 4] = sums;
        }
    }
}
@end

@program pathtrace3d_sky pathtrace3d_sky_cs

@cs pathtrace3d_cs
#define HAYLEN_LAYERS
@include_block pathtrace3d_view
@include_block haylen_srgb
@include_block haylen_brdf3d
@include_block haylen_shadings3d
layout(local_size_x=8, local_size_y=8) in;

// The table of the sky, and after it the second layer of the table of the reflection of GGX, one vector for each cell.
layout(binding=6) readonly buffer pathtrace3d_tables {
    vec4 path_tables[];
};

// Two vectors for each pixel: the sum of its light with the sum of its coverage, and what its first path met, its normal, its distance and its color, with the sum of the squares of its luminance.
layout(binding=7) buffer pathtrace3d_sums {
    uvec4 path_sums[];
};

vec4 haylen_ltc_lookup(int layer, vec2 place) {
    vec2 corner = min(floor(place), vec2(62.0));
    vec2 share = place - corner;
    int first = kPathSkyCells / 4 + int(corner.y) * 64 + int(corner.x);
    vec4 top = mix(path_tables[first], path_tables[first + 1], share.x);
    vec4 bottom = mix(path_tables[first + 64], path_tables[first + 65], share.x);
    return mix(top, bottom, share.y);
}

@include_block haylen_lobes3d
@include_block haylen_trace3d
@include_block haylen_path_material3d

vec3 haylen_toon_ramp(float n_dot_l, float bands, float softness) {
    return haylen_toon_steps(n_dot_l, bands, softness);
}

const vec3 kPathLuminance = vec3(0.2126, 0.7152, 0.0722);
const float kPathFar = 1e30;

// What a ray looks for: what the camera or a bounce of the light sees, the lamps past what holds their light back, or the sky and the areas of light past everything that they light.
const int kPathSees = 0;
const int kPathSeesCamera = 1;
const int kPathSeesLamp = 2;
const int kPathSeesSky = 3;

int path_ray = kPathSees;

// The share of the light of each color that the surfaces between a point and a light let through.
vec3 path_passed = vec3(1.0);

// The state of the random numbers of the path, and the numbers of its first choices, which the samples of a pixel spread evenly over.
uint path_random_state = 0u;
vec4 path_spread = vec4(0.0);

void path_step_random() {
    path_random_state = path_random_state * 747796405u + 2891336453u;
}

float path_random() {
    path_step_random();
    uint word = ((path_random_state >> ((path_random_state >> 28u) + 4u)) ^ path_random_state) * 277803737u;
    return float(((word >> 22u) ^ word) >> 8u) / 16777216.0;
}

vec2 path_random_pair() {
    float first = path_random();
    return vec2(first, path_random());
}

void path_seed(uvec2 pixel, uint index) {
    path_random_state = pixel.x * 1973u + pixel.y * 9277u + 1u;
    path_step_random();
    path_random_state ^= path_random_state >> 16u;
    vec4 start = vec4(path_random_pair(), path_random_pair());

    // The steps of the sequence are fractions of 32 bits, whose products wrap as whole numbers, so a late sample keeps every bit that an early one has.
    uvec4 steps = index * uvec4(3679390609u, 3152041523u, 2700274806u, 2313257605u);
    path_spread = fract(start + vec4(steps >> 8u) / 16777216.0);
    path_random_state += index * 26699u;
    path_step_random();
}

uint haylen_trace_root() {
    return uint(path_sample.w);
}

// Whether a ray stops at a triangle. A blended surface stops the share of the paths that its alpha covers and holds back that share of the light of a lamp, and a masked one stops where its alpha reaches the cutoff.
bool haylen_trace_accept(HaylenTraceHit hit, vec3 direction) {
    uint flags = path_instance_flags(hit.instance);
    bool shadow = path_ray == kPathSeesLamp;
    if (shadow ? (flags & kPathCastsShadows) == 0u : (flags & kPathShadowOnly) != 0u) {
        return false;
    }
    if (path_ray == kPathSeesCamera && (haylen_trace_places[hit.instance * 8u + 3u].w & uint(path_sample.z)) == 0u) {
        return false;
    }

    // The front of a triangle, in the space of its mesh, shows its corners in their order counter-clockwise.
    uvec4 corners = haylen_trace_corners[hit.triangle];
    vec3 corner = uintBitsToFloat(haylen_trace_points[corners.x].xyz);
    vec3 across = uintBitsToFloat(haylen_trace_points[corners.y].xyz) - corner;
    vec3 along = uintBitsToFloat(haylen_trace_points[corners.z].xyz) - corner;
    bool front = dot(cross(across, along), haylen_trace_turn(hit.instance, 0u, vec4(direction, 0.0))) < 0.0;
    uint material = path_find_material(hit.instance, hit.triangle);
    uint kind = path_records[material + kPathKind].x;
    if ((kind & kPathLeftOut) != 0u) {
        return false;
    }

    bool shown = shadow ? (kind & (front ? kPathFrontShadows : kPathBackShadows)) != 0u : front || (kind & (kPathDoubleSided | kPathVolume)) != 0u;
    if (!shown) {
        return false;
    }

    // A whole surface that lets no light through stops every ray without a look at its textures.
    float mode = path_material(material, kPathKind).w;
    float straight = path_material(material, 4u).x * (1.0 - path_material(material, 2u).x) * (1.0 - path_material(material, kPathLayerValues + 13u).w);
    if (mode < 0.5 && straight <= 0.0) {
        return true;
    }

    PathPoint point;
    point.material = material;
    point.instance = hit.instance;
    point.coordinates = path_find_coordinates(hit);
    point.color = path_find_color(hit);
    vec4 color = path_material(material, 7u).x > 0.5 ? path_material(material, 0u) * point.color : path_base_color(point);
    if (mode > 0.5 && mode < 1.5) {
        return color.a >= path_material(material, 1u).x;
    }
    if (path_ray == kPathSees || path_ray == kPathSeesCamera) {
        return mode < 1.5 || path_random() < color.a;
    }

    // The paths themselves find the light that a sky sends through glass, so the rays toward the sky stop at it, while a lamp, which no path meets, shines through in the color of the glass.
    vec3 clear = shadow && straight > 0.0 ? (front ? color.rgb * straight : vec3(1.0)) : vec3(0.0);
    path_passed *= mode > 1.5 ? mix(vec3(1.0), clear, color.a) : clear;
    return max(path_passed.r, max(path_passed.g, path_passed.b)) < 1e-4;
}

vec3 path_offset(vec3 position, vec3 normal) {
    vec3 size = abs(position);
    return position + normal * (1e-5 + 1e-5 * max(size.x, max(size.y, size.z)));
}

// The share of each color of the light between two points that arrives, for a ray that looks for a lamp or for the sky.
vec3 path_reach(vec3 origin, vec3 direction, float farthest, int looks) {
    HaylenTraceHit hit;
    path_ray = looks;
    path_passed = vec3(1.0);
    bool stopped = haylen_trace(origin, direction, farthest, true, hit);
    path_ray = kPathSees;
    return stopped ? vec3(0.0) : path_passed;
}

vec4 path_light(int index, int row) {
    return path_number(uint(path_lights.x + index * 5 + row));
}

bool path_light_reaches(int index, uint instance) {
    return (floatBitsToUint(path_light(index, 4).y) & haylen_trace_places[instance * 8u + 3u].w) != 0u;
}

// The light of the ambient and hemisphere lights along a direction, each a sky of the radiance E / pi, for diffuse light in the first place and for reflections in the second.
struct PathSky {
    vec3 diffuse;
    vec3 specular;
};

PathSky path_find_sky(vec3 direction, uint instance) {
    PathSky sky;
    vec3 environment = path_environment(direction, 0.0);
    sky.diffuse = environment * path_sky.x;
    sky.specular = environment * path_sky.y;
    for (int index = 0; index < path_lights.w; ++index) {
        if (path_light_reaches(index, instance)) {
            vec4 color = path_light(index, 2);
            vec3 below = path_light(index, 3).rgb;
            vec3 seen = mix(below, color.rgb, 0.5 - 0.5 * dot(direction, path_light(index, 1).xyz)) / kPathPi;
            sky.diffuse += seen;
            sky.specular += seen * color.a;
        }
    }
    return sky;
}

float path_sky_sum(int cell) {
    return cell < 0 ? 0.0 : path_tables[cell / 4][cell % 4];
}

// The density, over solid angle, of the directions that the table of the sky gives.
float path_sky_density(vec3 direction) {
    float radius = sqrt(max(1.0 - abs(direction.y), 0.0));
    float turn = atan(abs(direction.z), abs(direction.x)) * 2.0 / kPathPi;
    vec2 folded = vec2(radius - turn * radius, turn * radius);
    folded = direction.y < 0.0 ? vec2(1.0) - folded.yx : folded;
    folded *= vec2(direction.x < 0.0 ? -1.0 : 1.0, direction.z < 0.0 ? -1.0 : 1.0);
    ivec2 corner = clamp(ivec2((folded * 0.5 + 0.5) * float(kPathSkySide)), ivec2(0), ivec2(kPathSkySide - 1));
    int cell = corner.y * kPathSkySide + corner.x;
    float share = (path_sky_sum(cell) - path_sky_sum(cell - 1)) / path_sky_sum(kPathSkyCells - 1);
    return share * float(kPathSkyCells) / (4.0 * kPathPi);
}

vec3 path_pick_sky(vec2 random, float picked) {
    float wanted = picked * path_sky_sum(kPathSkyCells - 1);
    int low = 0;
    int high = kPathSkyCells - 1;
    for (int halving = 0; halving < 12; ++halving) {
        int middle = (low + high) / 2;
        if (path_sky_sum(middle) > wanted) {
            high = middle;
        } else {
            low = min(middle + 1, high);
        }
    }
    return path_sky_direction((vec2(float(high % kPathSkySide), float(high / kPathSkySide)) + random) / float(kPathSkySide));
}

// What a surface sends toward the view of the light along `l`, in the light that it scatters and the light that it reflects, each times the cosine of the light.
struct PathShare {
    vec3 diffuse;
    vec3 specular;
};

PathShare path_reflect(HaylenLobes lobes, vec3 normal, vec3 view, vec3 l) {
    PathShare share;
    vec3 whole = haylen_reflect_light(lobes, normal, view, l);
    lobes.diffuse_color = vec3(0.0);
    lobes.transmitted_color = vec3(0.0);
    share.specular = haylen_reflect_light(lobes, normal, view, l);
    share.diffuse = max(whole - share.specular, vec3(0.0));
    return share;
}

mat3 path_axes(vec3 normal) {
    vec3 across = normalize(cross(abs(normal.y) < 0.999 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0), normal));
    return mat3(across, cross(normal, across), normal);
}

mat3 path_lobe_axes(HaylenLobes lobes, vec3 normal) {
    return lobes.anisotropy > 0.0 ? mat3(lobes.along, lobes.across, normal) : path_axes(normal);
}

// A normal of the microfacets of GGX that the view sees, by the share of the view that each covers, after Heitz, and the density of the reflection of the view about such a normal.
vec3 path_pick_facet(vec3 view, vec2 alpha, vec2 random) {
    vec3 stretched = normalize(vec3(alpha * view.xy, view.z));
    float flat_length = dot(stretched.xy, stretched.xy);
    vec3 first = flat_length > 1e-12 ? vec3(-stretched.y, stretched.x, 0.0) / sqrt(flat_length) : vec3(1.0, 0.0, 0.0);
    vec3 second = cross(stretched, first);
    float radius = sqrt(random.x);
    float angle = 2.0 * kPathPi * random.y;
    float along = radius * cos(angle);
    float up = radius * sin(angle);
    float share = 0.5 * (1.0 + stretched.z);
    up = (1.0 - share) * sqrt(max(1.0 - along * along, 0.0)) + share * up;
    vec3 facet = along * first + up * second + sqrt(max(1.0 - along * along - up * up, 0.0)) * stretched;
    return normalize(vec3(alpha * facet.xy, max(facet.z, 1e-6)));
}

float path_facet_density(vec3 view, vec3 facet, vec2 alpha) {
    if (facet.z <= 0.0 || view.z <= 0.0) {
        return 0.0;
    }
    vec3 scaled = vec3(facet.xy / alpha, facet.z);
    float spread = dot(scaled, scaled);
    float distribution = 1.0 / (kPathPi * alpha.x * alpha.y * spread * spread);
    vec2 stretched = alpha * view.xy;
    return distribution / (2.0 * (view.z + sqrt(view.z * view.z + dot(stretched, stretched))));
}

// The shares of the paths that leave along the light that the surface scatters to its front and to its back, along its reflection, along the reflection back toward the light, and along the reflection of its clear coat.
struct PathChoice {
    float front;
    float back;
    float mirrored;
    float returned;
    float coat;
};

PathChoice path_choose(HaylenLobes lobes, vec3 normal, vec3 view) {
    float n_dot_v = max(dot(normal, view), 1e-4);
    vec3 head_on = mix(lobes.f0, lobes.film, lobes.iridescence);
    float reflected = dot((head_on * lobes.sky_share.x + lobes.f90 * lobes.sky_share.y) * lobes.energy, kPathLuminance);
    PathChoice choice;
    choice.front = dot(lobes.diffuse_color, kPathLuminance) * lobes.clearcoat_cover + dot(lobes.sheen_color, kPathLuminance) * lobes.sheen_share;
    choice.back = dot(lobes.transmitted_color, kPathLuminance) * lobes.clearcoat_cover;
    choice.mirrored = reflected * (1.0 - lobes.retroreflection) * lobes.clearcoat_cover;
    choice.returned = reflected * lobes.retroreflection * lobes.clearcoat_cover;
    choice.coat = lobes.clearcoat * haylen_clearcoat_fresnel(max(dot(lobes.clearcoat_normal, view), 0.0));
    float total = choice.front + choice.back + choice.mirrored + choice.returned + choice.coat;
    if (total < 1e-6) {
        return PathChoice(1.0, 0.0, 0.0, 0.0, 0.0);
    }

    // The scattered light always takes a share of the paths, since it alone reaches every direction in front.
    float least = 0.05 * total;
    choice.front = max(choice.front, least);
    total = choice.front + choice.back + choice.mirrored + choice.returned + choice.coat;
    return PathChoice(choice.front / total, choice.back / total, choice.mirrored / total, choice.returned / total, choice.coat / total);
}

float path_mirror_density(vec3 normal, mat3 axes, vec3 view, vec3 l, vec2 alpha) {
    vec3 facet = normalize(view + l);
    return dot(normal, l) > 0.0 ? path_facet_density(view * axes, facet * axes, alpha) : 0.0;
}

float path_density(HaylenLobes lobes, PathChoice choice, vec3 normal, vec3 view, vec3 l) {
    float facing = dot(normal, l);
    float density = facing > 0.0 ? choice.front * facing / kPathPi : choice.back * -facing / kPathPi;
    vec2 alpha = lobes.anisotropy > 0.0 ? vec2(lobes.alpha_along, lobes.alpha_across) : vec2(lobes.alpha);
    mat3 axes = path_lobe_axes(lobes, normal);
    if (choice.mirrored > 0.0) {
        density += choice.mirrored * path_mirror_density(normal, axes, view, l, alpha);
    }
    if (choice.returned > 0.0) {
        density += choice.returned * path_mirror_density(normal, axes, haylen_retro_view(normal, view), l, alpha);
    }
    if (choice.coat > 0.0) {
        density += choice.coat * path_mirror_density(lobes.clearcoat_normal, path_axes(lobes.clearcoat_normal), view, l, vec2(lobes.clearcoat_alpha));
    }
    return density;
}

vec3 path_pick_mirrored(mat3 axes, vec3 view, vec2 alpha, vec2 random) {
    vec3 facet = axes * path_pick_facet(view * axes, alpha, random);
    return reflect(-view, facet);
}

vec3 path_pick(HaylenLobes lobes, PathChoice choice, vec3 normal, vec3 view, float picked, vec2 random) {
    vec2 alpha = lobes.anisotropy > 0.0 ? vec2(lobes.alpha_along, lobes.alpha_across) : vec2(lobes.alpha);
    float scattered = choice.front + choice.back;
    if (picked < scattered) {
        float radius = sqrt(random.x);
        float angle = 2.0 * kPathPi * random.y;
        vec3 leaving = path_axes(normal) * vec3(radius * cos(angle), radius * sin(angle), sqrt(max(1.0 - random.x, 1e-6)));
        return picked < choice.front ? leaving : leaving - 2.0 * normal * dot(normal, leaving);
    }
    if (picked < scattered + choice.mirrored) {
        return path_pick_mirrored(path_lobe_axes(lobes, normal), view, alpha, random);
    }
    if (picked < scattered + choice.mirrored + choice.returned) {
        return path_pick_mirrored(path_lobe_axes(lobes, normal), haylen_retro_view(normal, view), alpha, random);
    }
    return path_pick_mirrored(path_axes(lobes.clearcoat_normal), view, vec2(lobes.clearcoat_alpha), random);
}

float path_weigh(float taken, float other) {
    float squared = taken * taken;
    return squared / max(squared + other * other, 1e-30);
}

// The unshadowed light of a lamp at a point: the direction toward it, its distance, and the light that reaches the point from there, with the size of its source as half of the angle that the point sees.
struct PathLamp {
    vec3 direction;
    float distance;
    vec3 light;
    float width;
};

PathLamp path_find_lamp(int index, vec3 position) {
    PathLamp lamp;
    vec4 place = path_light(index, 0);
    vec4 facing = path_light(index, 1);
    vec4 extra = path_light(index, 3);
    lamp.light = path_light(index, 2).rgb;
    int type = int(place.w + 0.5);
    if (type == 0) {
        lamp.direction = -facing.xyz;
        lamp.distance = kPathFar;
        lamp.width = extra.z * 0.5;
        return lamp;
    }

    vec3 to_light = place.xyz - position;
    lamp.distance = max(length(to_light), 1e-4);
    lamp.direction = to_light / lamp.distance;
    lamp.light *= haylen_fade_with_distance(lamp.distance, facing.w);
    lamp.width = extra.z / lamp.distance;
    if (type == 2) {
        float along = clamp((dot(-lamp.direction, facing.xyz) - extra.x) * extra.y, 0.0, 1.0);
        lamp.light *= along * along;
    }
    return lamp;
}

bool path_is_area(int index) {
    return path_light(index, 0).w > 4.5;
}

// The two halves of the sides of an area light, and the area that it lights with.
void path_find_sides(int index, out vec3 across, out vec3 up, out float area) {
    vec4 extra = path_light(index, 3);
    across = extra.xyz;
    up = normalize(cross(path_light(index, 1).xyz, across)) * extra.w;
    float half_sides = length(across) * extra.w;
    area = path_light(index, 0).w > 5.5 ? kPathPi * half_sides : 4.0 * half_sides;
}

float path_area_window(int index, vec3 position) {
    float ratio = length(path_light(index, 0).xyz - position) / path_light(index, 1).w;
    float window = clamp(1.0 - ratio * ratio * ratio * ratio, 0.0, 1.0);
    return window * window;
}

// A guess of the light that a lamp or an area of light gives a point, by which a path picks one of them.
float path_guess(int index, vec3 position, vec3 normal, bool passes) {
    if (!path_is_area(index)) {
        PathLamp lamp = path_find_lamp(index, position);
        float facing = dot(normal, lamp.direction);
        float reached = passes ? abs(facing) : max(facing + lamp.width, 0.0);
        return dot(abs(lamp.light), kPathLuminance) * min(reached + 0.05, 1.0) * (reached > 0.0 ? 1.0 : 0.0);
    }

    vec3 across;
    vec3 up;
    float area;
    path_find_sides(index, across, up, area);
    vec3 to_light = path_light(index, 0).xyz - position;
    if (dot(path_light(index, 1).xyz, to_light) >= 0.0) {
        return 0.0;
    }
    float reach2 = dot(across, across) + dot(up, up);
    if (!passes && dot(normal, to_light) < -sqrt(reach2)) {
        return 0.0;
    }
    return dot(abs(path_light(index, 2).rgb), kPathLuminance) * path_area_window(index, position) * area / (dot(to_light, to_light) + reach2 * 0.5);
}

// The light of one of the lamps and the areas of light, picked by its guess, that the surface sends toward the view. An area shares its light with the paths that meet it by the densities of both, for which the sum of the guesses stays.
vec3 path_light_directly(PathPoint point, PathSurface surface, PathChoice choice, vec3 view, out float total) {
    bool passes = choice.back > 0.0;
    total = 0.0;
    float taken = 0.0;
    int picked = -1;
    float random = path_random();
    for (int index = path_lights.w; index < path_lights.y; ++index) {
        if (!path_light_reaches(index, point.instance)) {
            continue;
        }
        float guess = path_guess(index, point.position, surface.normal, passes);
        total += guess;
        if (guess > 0.0 && random * total < guess) {
            random = random * total / guess;
            picked = index;
            taken = guess;
        } else if (total > 0.0) {
            random = (random * total - guess) / max(total - guess, 1e-30);
        }
    }
    if (picked < 0) {
        return vec3(0.0);
    }

    float share = taken / total;
    vec4 details = path_light(picked, 4);
    float specular = path_light(picked, 2).a;
    vec2 pair = path_random_pair();
    if (path_is_area(picked)) {
        vec3 across;
        vec3 up;
        float area;
        path_find_sides(picked, across, up, area);
        vec2 place = pair * 2.0 - 1.0;
        if (path_light(picked, 0).w > 5.5) {
            float radius = sqrt(pair.x);
            place = radius * vec2(cos(2.0 * kPathPi * pair.y), sin(2.0 * kPathPi * pair.y));
        }
        vec3 to_light = path_light(picked, 0).xyz + across * place.x + up * place.y - point.position;
        float distance = max(length(to_light), 1e-4);
        vec3 l = to_light / distance;
        float facing = -dot(path_light(picked, 1).xyz, l);
        if (facing <= 0.0) {
            return vec3(0.0);
        }
        PathShare reflected = path_reflect(surface.lobes, surface.normal, view, l);
        vec3 sent = reflected.diffuse + reflected.specular * specular;
        if (max(sent.r, max(sent.g, sent.b)) <= 0.0) {
            return vec3(0.0);
        }
        float density = share * distance * distance / (facing * area);
        float weight = path_weigh(density, path_density(surface.lobes, choice, surface.normal, view, l));
        vec3 start = path_offset(point.position, dot(point.face_normal, l) > 0.0 ? point.face_normal : -point.face_normal);
        vec3 reached = path_reach(start, l, distance * 0.9999, kPathSeesSky);
        return sent * path_light(picked, 2).rgb * reached * (path_area_window(picked, point.position) * weight / density);
    }

    PathLamp lamp = path_find_lamp(picked, point.position);
    HaylenLobes lobes = surface.lobes;
    haylen_widen_lobes(lobes, lamp.width * 0.5);
    lobes.highlight = specular;
    vec3 sent = haylen_reflect_light(lobes, surface.normal, view, lamp.direction) * lamp.light;
    if (dot(abs(sent), vec3(1.0)) <= 0.0) {
        return vec3(0.0);
    }

    // The highlight takes the size of the source as the raster gives it, and the shadow a point of the source, which softens its edge.
    vec3 reached = vec3(1.0);
    if (details.x > 0.0 && (path_instance_flags(point.instance) & kPathReceivesShadows) != 0u) {
        float radius = sqrt(pair.x) * lamp.width;
        vec3 l = normalize(path_axes(lamp.direction) * vec3(radius * cos(2.0 * kPathPi * pair.y), radius * sin(2.0 * kPathPi * pair.y), 1.0));
        vec3 start = path_offset(point.position, dot(point.face_normal, l) > 0.0 ? point.face_normal : -point.face_normal);
        reached = mix(vec3(1.0), path_reach(start, l, lamp.distance, kPathSeesLamp), details.x);
    }
    return sent * reached / share;
}

// The light of the sky from a direction of its table that the surface sends toward the view, shared with the paths that leave into the sky.
vec3 path_light_from_sky(PathPoint point, PathSurface surface, PathChoice choice, vec3 view) {
    if (path_sky.w < 0.5) {
        return vec3(0.0);
    }
    vec2 pair = path_random_pair();
    vec3 l = path_pick_sky(pair, path_random());
    PathShare reflected = path_reflect(surface.lobes, surface.normal, view, l);
    vec3 environment = path_environment(l, 0.0);
    vec3 sent = (reflected.diffuse * path_sky.x + reflected.specular * path_sky.y) * environment;
    if (max(sent.r, max(sent.g, sent.b)) <= 0.0) {
        return vec3(0.0);
    }
    float density = path_sky_density(l);
    float weight = path_weigh(density, path_density(surface.lobes, choice, surface.normal, view, l));
    vec3 start = path_offset(point.position, dot(point.face_normal, l) > 0.0 ? point.face_normal : -point.face_normal);
    return sent * path_reach(start, l, kPathFar, kPathSeesSky) * (weight / density);
}

// The light that a path leaves with from a surface, and what the lights that it may meet need to share their light with the lights that the surface looked for itself.
struct PathStep {
    vec3 position;
    vec3 normal;
    uint instance;
    float density;
    float guesses;
    bool passes;
    bool sharp;
};

// The areas of light that a ray meets before the distance, each of which only the paths that left a surface see.
vec3 path_meet_areas(vec3 origin, vec3 direction, float farthest, PathStep from, vec3 diffuse, vec3 specular) {
    vec3 light = vec3(0.0);
    for (int index = path_lights.w; index < path_lights.y; ++index) {
        if (!path_is_area(index) || !path_light_reaches(index, from.instance)) {
            continue;
        }

        vec3 facing = path_light(index, 1).xyz;
        float toward = -dot(facing, direction);
        float distance = dot(facing, origin - path_light(index, 0).xyz) / max(toward, 1e-6);
        if (toward <= 1e-6 || distance <= 0.0 || distance >= farthest) {
            continue;
        }

        vec3 across;
        vec3 up;
        float area;
        path_find_sides(index, across, up, area);
        vec3 place = origin + direction * distance - path_light(index, 0).xyz;
        vec2 met = vec2(dot(place, across) / dot(across, across), dot(place, up) / dot(up, up));
        bool disk = path_light(index, 0).w > 5.5;
        if (disk ? dot(met, met) > 1.0 : max(abs(met.x), abs(met.y)) > 1.0) {
            continue;
        }

        float weight = 1.0;
        if (!from.sharp && from.guesses > 0.0) {
            float share = path_guess(index, from.position, from.normal, from.passes) / from.guesses;
            weight = path_weigh(from.density, share * distance * distance / (toward * area));
        }
        vec4 color = path_light(index, 2);
        light += (diffuse + specular * color.a) * color.rgb * (path_area_window(index, from.position) * weight);
    }
    return light;
}

// The exact reflectance of the boundary between two clear bodies at the cosine of the light, for the ratio of the index of refraction behind it to the one before it.
float path_boundary(float cosine, float ratio) {
    float sine2 = (1.0 - cosine * cosine) / (ratio * ratio);
    if (sine2 >= 1.0) {
        return 1.0;
    }
    float inner = sqrt(1.0 - sine2);
    float across = (cosine - ratio * inner) / (cosine + ratio * inner);
    float along = (ratio * cosine - inner) / (ratio * cosine + inner);
    return 0.5 * (across * across + along * along);
}

// The normal of a facet of a rough clear surface, or the normal of a smooth one.
vec3 path_clear_facet(vec3 normal, vec3 view, float roughness) {
    if (roughness < 0.03) {
        return normal;
    }
    mat3 axes = path_axes(normal);
    return axes * path_pick_facet(view * axes, vec2(roughness * roughness), path_random_pair());
}

// The first point that a sample met, which steers the smoothing of the image: its normal, its distance and its color.
struct PathGuide {
    vec3 normal;
    float distance;
    vec3 color;
};

uint path_pack_guide_normal(vec3 normal) {
    vec3 folded = normal / (abs(normal.x) + abs(normal.y) + abs(normal.z));
    vec2 place = folded.z < 0.0 ? (1.0 - abs(folded.yx)) * vec2(folded.x < 0.0 ? -1.0 : 1.0, folded.y < 0.0 ? -1.0 : 1.0) : folded.xy;
    uvec2 halves = uvec2(ivec2(round(place * 32767.0)) & 65535);
    return halves.x | (halves.y << 16u);
}

// The light that one path brings back along a ray of the camera, with the share of it that hides the sky behind the view.
vec4 path_follow(vec3 origin, vec3 direction, inout PathGuide guide) {
    vec3 light = vec3(0.0);
    vec3 diffuse = vec3(1.0);
    vec3 specular = vec3(0.0);
    PathStep from = PathStep(origin, direction, 0u, 0.0, 0.0, false, true);
    bool seen = true;
    int bounces = 0;
    int channel = -1;
    int most = path_sample.y;
    for (int crossing = 0; crossing < 96; ++crossing) {
        HaylenTraceHit hit;
        path_ray = seen ? kPathSeesCamera : kPathSees;
        bool found = haylen_trace(origin, direction, kPathFar, false, hit);
        path_ray = kPathSees;
        if (!seen) {
            light += path_meet_areas(origin, direction, hit.distance, from, diffuse, specular);
        }

        // A path that nothing bent leaves the sky behind the view to show through what it crossed, and any other one takes the light of the sky.
        if (!found) {
            if (seen) {
                vec3 through = diffuse + specular;
                return vec4(light, 1.0 - dot(through, vec3(1.0 / 3.0)));
            }
            PathSky sky = path_find_sky(direction, from.instance);
            float weight = from.sharp || path_sky.w < 0.5 ? 1.0 : path_weigh(from.density, path_sky_density(direction));
            vec3 environment = path_environment(direction, 0.0);
            light += diffuse * (sky.diffuse - environment * path_sky.x * (1.0 - weight));
            light += specular * (sky.specular - environment * path_sky.y * (1.0 - weight));
            break;
        }

        vec3 through = diffuse + specular;
        PathPoint point = path_find_point(hit, origin, direction, path_random());
        vec3 view = -direction;
        uint kind = path_records[point.material + kPathKind].x;
        if ((kind & kPathUnlit) != 0u) {
            vec3 color = path_base_color(point).rgb;
            light += through * color;
            if (crossing == 0) {
                guide = PathGuide(point.face_normal, hit.distance, color);
            }
            break;
        }

        PathSurface surface = path_find_surface(point, view);
        if (crossing == 0) {
            guide = PathGuide(surface.normal, hit.distance, clamp(surface.lobes.diffuse_color + surface.lobes.transmitted_color + surface.lobes.f0, vec3(0.0), vec3(1.0)));
        }

        // Light that arrives at the back of the surface of a volume crossed the volume, which takes its share of each color.
        bool inside = surface.volume && !point.front;
        if (inside && surface.attenuation > 0.0) {
            through *= pow(surface.attenuation_color, vec3(hit.distance * surface.attenuation));
        }
        light += through * surface.emission * (inside ? 0.0 : 1.0);

        if (surface.straight > 0.0) {
            float ior = surface.ior;
            if (surface.volume && surface.dispersion > 0.0) {
                // A dispersive volume bends every color its own way, so a path that enters one follows a single color from there on.
                if (channel < 0) {
                    channel = min(int(path_random() * 3.0), 2);
                    through *= channel == 0 ? vec3(3.0, 0.0, 0.0) : (channel == 1 ? vec3(0.0, 3.0, 0.0) : vec3(0.0, 0.0, 3.0));
                }
                ior += float(channel - 1) * (ior - 1.0) * 0.025 * surface.dispersion;
            }

            vec3 facet = path_clear_facet(surface.normal, view, surface.roughness);
            float cosine = clamp(dot(view, facet), 0.0, 1.0);
            if (inside) {
                bool mirrored = path_random() < path_boundary(cosine, 1.0 / max(ior, 1.0));
                direction = mirrored ? reflect(-view, facet) : normalize(refract(-view, facet, ior));
                origin = path_offset(point.position, mirrored ? point.face_normal : -point.face_normal);
                if (dot(direction, point.face_normal) * (mirrored ? 1.0 : -1.0) <= 0.0) {
                    break;
                }
                seen = false;
                from.sharp = true;
                diffuse = vec3(0.0);
                specular = through;
                continue;
            }

            // The light that the surface does not reflect passes, bent by a volume, or straight through a thin wall, spread by its roughness.
            vec3 passed = surface.base_color * surface.straight * (1.0 - haylen_fresnel_schlick(vec3(path_boundary(1.0, ior)), vec3(1.0), dot(surface.normal, view)));
            float share = clamp(dot(passed, kPathLuminance) / max(dot(passed, kPathLuminance) + dot(surface.lobes.diffuse_color + surface.lobes.transmitted_color, kPathLuminance) + dot(surface.lobes.f0 * surface.lobes.sky_share.x + surface.lobes.f90 * surface.lobes.sky_share.y, kPathLuminance) + surface.lobes.clearcoat * 0.04, 1e-6), 0.05, 0.95);
            if (path_random() < share) {
                bool bent = surface.volume || surface.roughness >= 0.03;
                if (surface.volume) {
                    direction = normalize(refract(-view, facet, 1.0 / max(ior, 1.0)));
                } else if (bent) {
                    vec3 leaving = reflect(-view, facet);
                    direction = leaving - 2.0 * surface.normal * dot(surface.normal, leaving);
                }
                if (dot(direction, point.face_normal) >= 0.0) {
                    break;
                }
                through *= passed / share;
                origin = path_offset(point.position, -point.face_normal);
                seen = seen && !bent;
                from.instance = point.instance;
                from.sharp = true;
                diffuse = seen ? through : vec3(0.0);
                specular = seen ? vec3(0.0) : through;
                continue;
            }
            through /= 1.0 - share;
        }

        if (bounces >= most) {
            break;
        }

        // The surface looks for the lights itself, and then sends the path on along one of its reflections.
        PathChoice choice = path_choose(surface.lobes, surface.normal, view);
        float guesses = 0.0;
        light += through * path_light_directly(point, surface, choice, view, guesses);
        light += through * path_light_from_sky(point, surface, choice, view);

        float picked = crossing == 0 ? path_spread.z : path_random();
        vec2 pair = crossing == 0 ? vec2(path_spread.w, path_random()) : path_random_pair();
        vec3 leaving = path_pick(surface.lobes, choice, surface.normal, view, picked, pair);
        float density = path_density(surface.lobes, choice, surface.normal, view, leaving);
        float side = dot(surface.normal, leaving);
        if (density <= 0.0 || side * dot(point.face_normal, leaving) <= 0.0) {
            break;
        }
        PathShare reflected = path_reflect(surface.lobes, surface.normal, view, leaving);
        diffuse = through * reflected.diffuse / density;
        specular = through * reflected.specular / density;
        ++bounces;

        // A path that carries little light ends at random, and the ones that go on carry the light of those that ended.
        if (bounces > 3) {
            vec3 carried = diffuse + specular;
            float stays = clamp(max(carried.r, max(carried.g, carried.b)), 0.05, 0.95);
            if (path_random() >= stays) {
                break;
            }
            diffuse /= stays;
            specular /= stays;
        }
        if (max(max(diffuse.r + specular.r, diffuse.g + specular.g), diffuse.b + specular.b) <= 0.0) {
            break;
        }

        from = PathStep(point.position, surface.normal, point.instance, density, guesses, choice.back > 0.0, false);
        origin = path_offset(point.position, side > 0.0 ? point.face_normal : -point.face_normal);
        direction = leaving;
        seen = false;
    }
    return vec4(light, 1.0);
}

void main() {
    int tile = path_image.z + int(gl_WorkGroupID.x);
    ivec2 pixel = ivec2(tile % path_image.w, tile / path_image.w) * 8 + ivec2(gl_LocalInvocationID.xy);
    if (pixel.x >= path_image.x || pixel.y >= path_image.y) {
        return;
    }

    path_seed(uvec2(pixel), uint(path_sample.x));

    // The first sample goes through the middle of the pixel, so its guide steps with the pixels alone.
    vec2 place = vec2(pixel) + (path_sample.x == 0 ? vec2(0.5) : path_spread.xy);
    vec3 origin = path_origin.xyz + path_origin_across.xyz * place.x + path_origin_down.xyz * place.y;
    vec3 direction = normalize(path_direction.xyz + path_direction_across.xyz * place.x + path_direction_down.xyz * place.y);
    PathGuide guide = PathGuide(-direction, 0.0, vec3(1.0));
    vec4 light = path_follow(origin, direction, guide);

    // A number past the range of floats, which its bits tell on every device, would stay in the sum of the pixel for good.
    uvec4 exponents = floatBitsToUint(light) & uvec4(0x7F800000u);
    if (any(equal(exponents, uvec4(0x7F800000u)))) {
        light = vec4(0.0, 0.0, 0.0, 1.0);
    }

    int first = (pixel.y * path_image.x + pixel.x) * 2;
    float luminance = dot(light.rgb, kPathLuminance);
    if (path_sample.x == 0) {
        uvec3 color = uvec3(round(guide.color * 255.0));
        path_sums[first] = floatBitsToUint(light);
        path_sums[first + 1] = uvec4(path_pack_guide_normal(guide.normal), floatBitsToUint(guide.distance), color.r | (color.g << 8u) | (color.b << 16u), floatBitsToUint(luminance * luminance));
        return;
    }
    path_sums[first] = floatBitsToUint(uintBitsToFloat(path_sums[first]) + light);
    path_sums[first + 1].w = floatBitsToUint(uintBitsToFloat(path_sums[first + 1].w) + luminance * luminance);
}
@end

@program pathtrace3d pathtrace3d_cs

@cs pathtrace3d_smooth_cs
layout(local_size_x=8, local_size_y=8) in;

// The size of the image with the texels between the lookups of the pass, and the count of its samples.
layout(binding=0) uniform pathtrace3d_smooth_params {
    ivec4 smooth_image;
    vec4 smooth_settings;
};

layout(binding=0) readonly buffer pathtrace3d_smooth_sums {
    uvec4 smooth_sums[];
};

layout(binding=1) readonly buffer pathtrace3d_smooth_source {
    vec4 smooth_source[];
};

layout(binding=2) buffer pathtrace3d_smooth_target {
    vec4 smooth_target[];
};

@include_block haylen_trace_directions

const vec3 kSmoothLuminance = vec3(0.2126, 0.7152, 0.0722);

vec3 smooth_albedo(int place) {
    uint packed = smooth_sums[place * 2 + 1].z;
    return max(vec3(float(packed & 255u), float((packed >> 8u) & 255u), float((packed >> 16u) & 255u)) / 255.0, vec3(0.02));
}

// The light of a pixel over its color, so the smoothing keeps the pattern of the surface, with its coverage.
vec4 smooth_read(int place) {
    if (smooth_image.z > 1) {
        return smooth_source[place];
    }
    vec4 light = uintBitsToFloat(smooth_sums[place * 2]) / smooth_settings.x;
    return vec4(light.rgb / smooth_albedo(place), light.a);
}

// One pass of the filter of holes, which blends every pixel with 24 around it that lie farther apart in each pass, by how alike their surfaces are and how much noise the samples of the pixel left.
void main() {
    ivec2 pixel = ivec2(gl_GlobalInvocationID.xy);
    if (pixel.x >= smooth_image.x || pixel.y >= smooth_image.y) {
        return;
    }

    const float kernel[3] = float[3](0.375, 0.25, 0.0625);
    int here = pixel.y * smooth_image.x + pixel.x;
    vec4 center = smooth_read(here);
    uvec4 guide = smooth_sums[here * 2 + 1];
    vec3 normal = haylen_trace_unpack_direction(guide.x);
    float distance = uintBitsToFloat(guide.y);
    vec3 albedo = smooth_albedo(here);
    float mean = dot(uintBitsToFloat(smooth_sums[here * 2].rgb), kSmoothLuminance) / smooth_settings.x;
    float variance = max(uintBitsToFloat(guide.w) / smooth_settings.x - mean * mean, 0.0) / smooth_settings.x;
    float noise = sqrt(variance) / max(dot(albedo, kSmoothLuminance), 0.02);

    vec4 sum = vec4(0.0);
    float total = 0.0;
    for (int row = -2; row <= 2; ++row) {
        for (int column = -2; column <= 2; ++column) {
            ivec2 place = pixel + ivec2(column, row) * smooth_image.z;
            if (place.x < 0 || place.y < 0 || place.x >= smooth_image.x || place.y >= smooth_image.y) {
                continue;
            }

            int there = place.y * smooth_image.x + place.x;
            vec4 light = smooth_read(there);
            uvec4 other = smooth_sums[there * 2 + 1];
            float weight = kernel[abs(row)] * kernel[abs(column)];
            float turned = max(dot(normal, haylen_trace_unpack_direction(other.x)), 0.0);
            float apart = abs(uintBitsToFloat(other.y) - distance) / max(distance * 0.002 * length(vec2(column, row)) * float(smooth_image.z), 1e-6);
            vec3 painted = abs(smooth_albedo(there) - albedo);
            float differs = abs(dot(light.rgb - center.rgb, kSmoothLuminance)) / max(noise * 2.0 / float(smooth_image.z), 1e-5);
            weight *= pow(turned, 64.0) * exp(-min(apart, 40.0) - min(differs, 40.0) - 8.0 * (painted.r + painted.g + painted.b));
            if (row == 0 && column == 0) {
                weight = kernel[0] * kernel[0];
            }
            sum += light * weight;
            total += weight;
        }
    }

    vec4 smoothed = sum / total;
    smooth_target[here] = smooth_image.w > 0 ? vec4(smoothed.rgb * albedo, smoothed.a) : smoothed;
}
@end

@program pathtrace3d_smooth pathtrace3d_smooth_cs

@fs pathtrace3d_show_fs
// The size of the image in pixels, whether the smoothed light shows, and the first tile that the sample under way has yet to reach, and the samples that the tiles after it hold, the exposure of the view, whether its image keeps the light compressed and whether its format holds no light below 0.
layout(binding=0) uniform pathtrace3d_show_params {
    ivec4 show_image;
    vec4 show_settings;
};

// The rays of the pixels, as `pathtrace3d_params` holds them.
layout(binding=2) uniform pathtrace3d_show_rays {
    vec4 show_origin;
    vec4 show_origin_across;
    vec4 show_origin_down;
    vec4 show_direction;
    vec4 show_direction_across;
    vec4 show_direction_down;
};

#ifdef HAYLEN_STORAGE_BUFFERS
layout(binding=0) readonly buffer pathtrace3d_show_sums {
    uvec4 show_sums[];
};

layout(binding=1) readonly buffer pathtrace3d_show_smoothed {
    vec4 show_smoothed[];
};

vec4 show_light(ivec2 pixel) {
    int place = pixel.y * show_image.x + pixel.x;
    if (show_image.z > 0) {
        return show_smoothed[place];
    }

    // The tiles that the sample under way reached hold one more than the others.
    int tile = (pixel.y / 8) * ((show_image.x + 7) / 8) + pixel.x / 8;
    return uintBitsToFloat(show_sums[place * 2]) / (show_settings.x + (tile < show_image.w ? 1.0 : 0.0));
}

// How far the first surface of a pixel lies along its ray. The first sample of a pixel on an edge may miss the surface that later ones met, so such a pixel takes the distance of its nearest neighbor.
float show_distance(ivec2 pixel) {
    float found = uintBitsToFloat(show_sums[(pixel.y * show_image.x + pixel.x) * 2 + 1].y);
    if (found > 0.0) {
        return found;
    }

    for (int row = -1; row <= 1; ++row) {
        for (int column = -1; column <= 1; ++column) {
            ivec2 place = clamp(pixel + ivec2(column, row), ivec2(0), show_image.xy - 1);
            float other = uintBitsToFloat(show_sums[(place.y * show_image.x + place.x) * 2 + 1].y);
            found = other > 0.0 && (found == 0.0 || other < found) ? other : found;
        }
    }
    return found;
}
#else
// A device without storage buffers traces no paths, so nothing draws this program there.
vec4 show_light(ivec2 pixel) {
    return vec4(0.0);
}

float show_distance(ivec2 pixel) {
    return 0.0;
}
#endif

in vec2 uv;
out vec4 frag_color;

@include_block haylen_gamut3d
@include_block haylen_view_lights3d
@include_block haylen_media3d
@include_block haylen_air3d
@include_block haylen_view_fog3d

// The paths cross no fog, so the fog of the view lies over their image by the distance of the first surface of each pixel, as it lies over a surface that the view draws.
vec4 show_fogged(ivec2 pixel, vec4 light) {
    if (!haylen_has_fog() || light.a <= 0.0) {
        return light;
    }

    vec2 place = vec2(pixel) + 0.5;
    vec3 origin = show_origin.xyz + show_origin_across.xyz * place.x + show_origin_down.xyz * place.y;
    vec3 direction = normalize(show_direction.xyz + show_direction_across.xyz * place.x + show_direction_down.xyz * place.y);
    vec3 point = origin + direction * show_distance(pixel);
    vec4 fog = haylen_fog_ray(point, direction, dot(point - haylen_lights_eye(), direction), place, 0);
    return haylen_media_blend(light, fog, light.a, false);
}

void main() {
    ivec2 pixel = min(ivec2(uv * vec2(show_image.xy)), show_image.xy - 1);
    vec4 light = show_fogged(pixel, show_light(pixel));
    vec3 shown = light.rgb * show_settings.y;
    if (show_settings.w > 0.5) {
        shown = haylen_fit_gamut(shown, vec3(0.2126, 0.7152, 0.0722));
    }
    if (show_settings.z > 0.5) {
        shown = shown / (1.0 + shown);
    }
    frag_color = vec4(max(shown, vec3(0.0)), clamp(light.a, 0.0, 1.0));
}
@end

@program pathtrace3d_show screen_vs pathtrace3d_show_fs

@block pathtrace3d_copy
// The mip level that a lookup reads, the lookups along each side of the texels that a pixel covers, 1 over the side of the layer in pixels, and whether the sampler decodes the colors, which the layer keeps with the curve of sRGB, with the layer of an array.
layout(binding=0) uniform pathtrace3d_copy_params {
    vec4 copy_settings;
    vec4 copy_source;
};

in vec2 uv;
out vec4 frag_color;

vec4 copy_read(vec2 place);

void main() {
    int lookups = int(copy_settings.y + 0.5);
    vec4 sum = vec4(0.0);
    for (int row = 0; row < 16; ++row) {
        if (row >= lookups) {
            break;
        }
        for (int column = 0; column < 16; ++column) {
            if (column >= lookups) {
                break;
            }
            vec2 share = (vec2(column, row) + 0.5) / float(lookups) - 0.5;
            sum += copy_read(uv + share * copy_settings.z);
        }
    }
    vec4 value = sum / float(lookups * lookups);
    frag_color = copy_settings.w > 0.5 ? vec4(haylen_encode_srgb(value.rgb), value.a) : value;
}
@end

@fs pathtrace3d_texture_fs
layout(binding=0) uniform texture2D copy_image;
layout(binding=0) uniform sampler copy_sampler;
@include_block haylen_encode
@include_block pathtrace3d_copy

vec4 copy_read(vec2 place) {
    return textureLod(sampler2D(copy_image, copy_sampler), place, copy_settings.x);
}
@end

@program pathtrace3d_texture screen_vs pathtrace3d_texture_fs

@fs pathtrace3d_layer_fs
layout(binding=0) uniform texture2DArray copy_image;
layout(binding=0) uniform sampler copy_sampler;
@include_block haylen_encode
@include_block pathtrace3d_copy

vec4 copy_read(vec2 place) {
    return textureLod(sampler2DArray(copy_image, copy_sampler), vec3(place, copy_source.x), copy_settings.x);
}
@end

@program pathtrace3d_layer screen_vs pathtrace3d_layer_fs
