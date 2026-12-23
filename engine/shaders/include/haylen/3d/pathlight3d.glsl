// The light that the compute programs of 3D gather along their rays, which the path tracer and the light probes that follow their world share.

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
@end

// The rays toward the lights of a world. A program that pastes it has `haylen_brdf3d`, `haylen_path_sky3d`, `haylen_trace3d` and `haylen_path_material3d` before it, and declares `path_lights` in its uniform block, the first record of the lights, their count and in its fourth number the count of the ambient and hemisphere lights, which come first. It defines `path_seen_layers`, the layers of the instances that its camera or its light probe sees.
@block haylen_path_lights3d
const vec3 kPathLuminance = vec3(0.2126, 0.7152, 0.0722);
const float kPathFar = 1e30;

uint path_seen_layers();

// What a ray looks for: what the camera or a bounce of the light sees, the lamps past what holds their light back, the sky and the areas of light past everything that they light, or what lies around a light probe, whose rays stop at both sides of every surface.
const int kPathSees = 0;
const int kPathSeesCamera = 1;
const int kPathSeesLamp = 2;
const int kPathSeesSky = 3;
const int kPathSeesProbe = 4;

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
    if ((path_ray == kPathSeesCamera || path_ray == kPathSeesProbe) && (haylen_trace_places[hit.instance * 8u + 3u].w & path_seen_layers()) == 0u) {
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

    bool seen = front || path_ray == kPathSeesProbe || (kind & (kPathDoubleSided | kPathVolume)) != 0u;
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

mat3 path_axes(vec3 normal) {
    vec3 across = normalize(cross(abs(normal.y) < 0.999 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0), normal));
    return mat3(across, cross(normal, across), normal);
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

// One of the lamps and the areas of light that reach the instance, picked by its guess, or -1 without one, with its guess and the sum of all of them.
int path_pick_light(uint instance, vec3 position, vec3 normal, bool passes, out float taken, out float total) {
    total = 0.0;
    taken = 0.0;
    int picked = -1;
    float random = path_random();
    for (int index = path_lights.w; index < path_lights.y; ++index) {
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
@end
