// The light that the compute programs of 3D gather along their rays, which the path tracer, the light probes that follow their world and the bake of light maps share.

// The sky of the environment. A program that pastes it declares a uniform block before it with `path_sky_turn`, the inverse of the turn of the sky as a quaternion, and `path_sky`, whose fourth number is 1 where the world has a sky.
@block haylen_path_sky3d
const float kPathPi = 3.14159265;

layout(binding=0) uniform textureCube path_sky_cube;
layout(binding=0) uniform sampler path_sky_sampler;

// The light of the sky of the environment that a direction looks along.
vec3 path_environment(vec3 direction, float level) {
    if (path_sky.w < 0.5) {
        return vec3(0.0);
    }
    vec4 turn = path_sky_turn;
    vec3 turned = direction + 2.0 * cross(turn.xyz, cross(turn.xyz, direction) + turn.w * direction);
    return textureLod(samplerCube(path_sky_cube, path_sky_sampler), turned, level).rgb;
}

// The cells along each side of the table of the sky, whose octahedral map gives every cell the same share of the sphere.
const int kPathSkySide = 64;
const int kPathSkyCells = 4096;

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
@end

// The program that writes the table of the sky. The one that pastes it declares the uniform block of `haylen_path_sky3d` and pastes that block before it.
@block haylen_path_sky_fill3d
layout(local_size_x=1) in;

// The sums of the light of the cells up to each one, four to a vector.
layout(binding=6) buffer path_sky_table {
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
        sums = vec4(sums.yzw, sum);
        if (cell % 4 == 3) {
            path_sky_sums[cell / 4] = sums;
        }
    }
}
@end

// The rays toward the lights of a world. A program that pastes it has `haylen_brdf3d`, `haylen_path_sky3d`, `haylen_trace3d` and `haylen_path_material3d` before it, and declares `path_lights` in its uniform block, the first record of the lights, their count and in its fourth number the count of the ambient and hemisphere lights, which come first. It defines `path_seen_layers`, the layers of the instances that its camera or its light probe sees.
@block haylen_path_lights3d
const vec3 kPathLuminance = vec3(0.2126, 0.7152, 0.0722);
const float kPathFar = 1e30;

uint path_seen_layers();

// What a ray looks for: what the camera or a bounce of the light sees, the lamps past what holds their light back, the sky and the areas of light past everything that they light, what lies around a light probe, whose rays stop at both sides of every surface, or the sky for paths that stop there too.
const int kPathSees = 0;
const int kPathSeesCamera = 1;
const int kPathSeesLamp = 2;
const int kPathSeesSky = 3;
const int kPathSeesProbe = 4;
const int kPathSeesOpenSky = 5;

int path_ray = kPathSees;

// The share of the light of each color that the surfaces between a point and a light let through.
vec3 path_passed = vec3(1.0);

// The state of the random numbers of the rays.
uint path_random_state = 0u;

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

// Whether a ray stops at a triangle. A blended surface stops the share of the paths that its alpha covers and holds back that share of the light of a lamp, and a masked one stops where its alpha reaches the cutoff.
bool haylen_trace_accept(HaylenTraceHit hit, vec3 direction) {
    uint flags = path_instance_flags(hit.instance);
    bool shadow = path_ray == kPathSeesLamp;
    if (shadow ? (flags & kPathCastsShadows) == 0u : (flags & kPathShadowOnly) != 0u) {
        return false;
    }
    if ((path_ray == kPathSeesCamera || path_ray == kPathSeesProbe) && (path_instance(hit.instance).w & path_seen_layers()) == 0u) {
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

    bool seen = front || path_ray == kPathSeesProbe || path_ray == kPathSeesOpenSky || (kind & (kPathDoubleSided | kPathVolume)) != 0u;
    bool shown = shadow ? (kind & (front ? kPathFrontShadows : kPathBackShadows)) != 0u : seen;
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
    if (path_ray == kPathSees || path_ray == kPathSeesCamera || path_ray == kPathSeesProbe) {
        return mode < 1.5 || path_random() < color.a;
    }

    // The paths themselves find the light that a sky sends through glass, so the rays toward the sky stop at it, while a lamp, which no path meets, shines through in the color of the glass. A volume takes its color once, where the light meets its front, and a thin wall takes it from either side.
    bool colors = front || (kind & kPathVolume) == 0u;
    vec3 clear = shadow && straight > 0.0 ? (colors ? color.rgb * straight : vec3(1.0)) : vec3(0.0);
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

// Whether a light lights what stands in some layers.
bool path_light_shares(int index, uint layers) {
    return (floatBitsToUint(path_light(index, 4).y) & layers) != 0u;
}

bool path_light_reaches(int index, uint instance) {
    return path_light_shares(index, path_instance(instance).w);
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

// One of the lamps and the areas of light before `end` that reach the instance, picked by its guess, or -1 without one, with its guess and the sum of all of them.
int path_pick_light(int end, uint instance, vec3 position, vec3 normal, bool passes, out float taken, out float total) {
    total = 0.0;
    taken = 0.0;
    int picked = -1;
    float random = path_random();
    for (int index = path_lights.w; index < end; ++index) {
        if (!path_light_reaches(index, instance)) {
            continue;
        }
        float guess = path_guess(index, position, normal, passes);
        total += guess;
        if (guess > 0.0 && random * total < guess) {
            random = random * total / guess;
            picked = index;
            taken = guess;
        } else if (total > 0.0) {
            random = (random * total - guess) / max(total - guess, 1e-30);
        }
    }
    return picked;
}

// A place of an area of light: the direction and the distance to it from a point, and the density of the directions that such places give, which is 0 where the area faces away.
struct PathAim {
    vec3 direction;
    float distance;
    float density;
};

PathAim path_aim_at_area(int index, vec3 position, vec2 pair) {
    vec3 across;
    vec3 up;
    float area;
    path_find_sides(index, across, up, area);
    vec2 place = pair * 2.0 - 1.0;
    if (path_light(index, 0).w > 5.5) {
        float radius = sqrt(pair.x);
        place = radius * vec2(cos(2.0 * kPathPi * pair.y), sin(2.0 * kPathPi * pair.y));
    }
    PathAim aim;
    vec3 to_light = path_light(index, 0).xyz + across * place.x + up * place.y - position;
    aim.distance = max(length(to_light), 1e-4);
    aim.direction = to_light / aim.distance;
    float facing = -dot(path_light(index, 1).xyz, aim.direction);
    aim.density = facing > 0.0 ? aim.distance * aim.distance / (facing * area) : 0.0;
    return aim;
}

// The start of a ray that leaves a point along a direction, on the side of the surface that the direction leaves from.
vec3 path_leave(PathPoint point, vec3 direction) {
    return path_offset(point.position, dot(point.face_normal, direction) > 0.0 ? point.face_normal : -point.face_normal);
}

// The share of the light of a lamp that reaches a point, whose shadow looks for a place of the source, which softens its edge.
vec3 path_reach_lamp(PathPoint point, PathLamp lamp, float shadows, vec2 pair) {
    if (shadows <= 0.0 || (path_instance_flags(point.instance) & kPathReceivesShadows) == 0u) {
        return vec3(1.0);
    }
    float radius = sqrt(pair.x) * lamp.width;
    vec3 l = normalize(path_axes(lamp.direction) * vec3(radius * cos(2.0 * kPathPi * pair.y), radius * sin(2.0 * kPathPi * pair.y), 1.0));
    return mix(vec3(1.0), path_reach(path_leave(point, l), l, lamp.distance, kPathSeesLamp), shadows);
}

// The illuminance that one of the lamps and the areas of light, picked by its guess, gives the two sides of a surface.
void path_add_lamp(int end, PathPoint point, bool passes, inout vec3 front, inout vec3 back) {
    float taken;
    float total;
    int picked = path_pick_light(end, point.instance, point.position, point.normal, passes, taken, total);
    if (picked < 0) {
        return;
    }

    vec2 pair = path_random_pair();
    vec3 direction;
    vec3 light;
    if (path_is_area(picked)) {
        PathAim aim = path_aim_at_area(picked, point.position, pair);
        if (aim.density <= 0.0) {
            return;
        }
        direction = aim.direction;
        light = path_light(picked, 2).rgb * path_reach(path_leave(point, direction), direction, aim.distance * 0.9999, kPathSeesLamp) * (path_area_window(picked, point.position) / aim.density);
    } else {
        PathLamp lamp = path_find_lamp(picked, point.position);
        direction = lamp.direction;
        light = lamp.light * path_reach_lamp(point, lamp, path_light(picked, 4).x, pair);
    }

    float facing = dot(point.normal, direction);
    front += light * (max(facing, 0.0) * total / taken);
    back += light * (max(-facing, 0.0) * total / taken);
}
@end

// The light of a sky that a path may meet or look for, by the table of `haylen_path_sky_fill3d`. A program that pastes it has `haylen_path_lights3d` before it and defines `path_sky_sum`, the sum of the light of the cells of the table up to one, and 0 for the cell before the first.
@block haylen_path_sky_table3d
float path_sky_sum(int cell);

// The numbers of the first choices of a path, which the samples of a pixel spread evenly over.
vec4 path_spread = vec4(0.0);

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

float path_weigh(float taken, float other) {
    float squared = taken * taken;
    return squared / max(squared + other * other, 1e-30);
}
@end

// The surfaces as light that scatters evenly meets them. A program that pastes it has `haylen_path_material3d` before it.
@block haylen_path_matter3d
// What a surface does with light that falls on it, in shares of each color: what it scatters back and what it scatters through to its other side, with the light that it sends out itself and the share of the light that it lets through straight.
struct PathMatter {
    vec3 scattered;
    vec3 passed;
    vec3 emission;
    vec3 straight;
};

PathMatter path_find_matter(PathPoint point) {
    uint material = point.material;
    vec3 base = path_base_color(point).rgb;
    float metallic = path_material(material, 2u).x * path_texture(point, 1u, vec4(1.0)).b;
    float transmission = path_material(material, 4u).x * path_map(point, 19u, vec4(1.0)).r * (1.0 - metallic);
    vec4 through = path_material(material, kPathLayerValues + 5u);
    float diffuse_transmission = through.w * path_map(point, 10u, vec4(1.0)).a;
    vec4 specular = path_material(material, kPathLayerValues + 2u);
    float mirrored = 0.04 * specular.w * path_map(point, 5u, vec4(1.0)).a;

    // The body under the surface takes the light that the surface does not mirror, and a metal mirrors all that it does not take, in its color.
    vec3 body = base * (1.0 - metallic) * (1.0 - transmission) * (1.0 - mirrored);
    PathMatter matter;
    matter.scattered = body * (1.0 - diffuse_transmission) + mix(vec3(mirrored), base, metallic);
    matter.passed = body * diffuse_transmission * through.rgb * haylen_decode_srgb(path_map(point, 11u, vec4(1.0)).rgb);
    matter.emission = path_material(material, 3u).rgb * haylen_decode_srgb(path_texture(point, 4u, vec4(1.0)).rgb);
    matter.straight = base * transmission;
    return matter;
}
@end
