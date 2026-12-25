// The programs of the volume of voxels that `haylen/3d/voxels3d.glsl` reads. `voxels3d_fill` finds the closest surface of every voxel of the blocks that changed, in the trees of the scene that rays meet, with its color, its normal and the light that it sends out itself. `voxels3d_light` gives the surfaces in the voxels the light of the lamps, of the sky and of the volume itself, so the light goes around one more corner in every round. `voxels3d_shrink` keeps a copy of the light at half its size, which the next round reads while it writes the light.
@include haylen/screen.glsl
@include haylen/tone.glsl
@include haylen/3d/brdf3d.glsl
@include haylen/3d/lobes3d.glsl
@include haylen/3d/trace3d.glsl
@include haylen/3d/pathmaterial3d.glsl
@include haylen/3d/pathlight3d.glsl
@include haylen/3d/view3d.glsl
@include haylen/3d/voxels3d.glsl

@block voxels3d_params
// The sky and the lights of the paths of `haylen/3d/pathlight3d.glsl`, the lowest corner of the level in the world with the size of a voxel, the voxels of the level along each axis with the root of the tree of the world, the voxel of the images that the lowest corner of the level lies in with the number of the level, and the blocks of the dispatch, four to a vector, each the place of a block in the level with 8 bits for each axis.
layout(binding=0) uniform voxels3d_params {
    vec4 path_sky_turn;
    vec4 path_sky;
    ivec4 path_lights;
    vec4 voxel_corner;
    ivec4 voxel_counts;
    ivec4 voxel_start;
    ivec4 voxel_blocks[64];
};

// The voxels along each side of a block.
const int kVoxelBlock = 8;

ivec3 voxel_block(int index) {
    int packed = voxel_blocks[index / 4][index % 4];
    return ivec3(packed & 255, (packed >> 8) & 255, (packed >> 16) & 255) * kVoxelBlock;
}

// The voxel of the images that holds a voxel of the level.
ivec3 voxel_texel(ivec3 voxel) {
    ivec3 turned = voxel + voxel_start.xyz;
    return turned - voxel_counts.xyz * ivec3(greaterThanEqual(turned, voxel_counts.xyz));
}
@end

@block voxels3d_scene
#define HAYLEN_LAYERS
@include_block voxels3d_params
@include_block haylen_srgb
@include_block haylen_brdf3d
@include_block haylen_shadings3d

// The volume takes every surface as one that scatters its light evenly, so nothing reads the tables of the reflections.
vec4 haylen_ltc_lookup(int layer, vec2 place) {
    return vec4(0.0);
}

@include_block haylen_lobes3d
@include_block haylen_trace3d
@include_block haylen_path_material3d
@include_block haylen_view3d

vec3 haylen_toon_ramp(float n_dot_l, float bands, float softness) {
    return haylen_toon_steps(n_dot_l, bands, softness);
}

uint haylen_trace_root() {
    return uint(voxel_counts.w);
}

// Eight groups of 64 voxels fill a block, and the groups of the blocks follow each other.
ivec3 voxel_place() {
    int group = int(gl_WorkGroupID.x);
    int part = group % 8;
    return voxel_block(group / 8) + ivec3(part & 1, (part >> 1) & 1, part >> 2) * 4 + ivec3(gl_LocalInvocationID);
}

vec3 voxel_center(ivec3 voxel) {
    return voxel_corner.xyz + (vec3(voxel) + 0.5) * voxel_corner.w;
}
@end

@cs voxels3d_fill_cs
layout(local_size_x=4, local_size_y=4, local_size_z=4) in;
@include_block voxels3d_scene
@include_block haylen_path_matter3d
@include_block haylen_voxel_reach3d

// The square root of the color with the distance to the surface over `kHaylenVoxelReach` voxels in 7 bits, whose highest bit marks a voxel behind it, and the folded normal with the light that the surface sends out itself, 4 bits for each color and 4 for the power of 2 that they share. Then the 32 layers of the instance, 8 in each number.
layout(binding=0, rgba8) uniform writeonly image3D voxel_surfaces;
layout(binding=1, rgba8) uniform writeonly image3D voxel_normals;
layout(binding=2, rgba8) uniform writeonly image3D voxel_layers;

// A bounce sends at most this share of the light on, so the light of a closed white room settles at ten times the light of its lamps.
const float kVoxelMostReflected = 0.9;

// The place of a triangle that lies closest to a point, as the weights of its second and third corner.
vec2 voxel_closest(vec3 position, vec3 corner, vec3 across, vec3 along) {
    vec3 from = position - corner;
    float across_from = dot(across, from);
    float along_from = dot(along, from);
    if (across_from <= 0.0 && along_from <= 0.0) {
        return vec2(0.0);
    }

    vec3 from_second = from - across;
    float across_second = dot(across, from_second);
    float along_second = dot(along, from_second);
    if (across_second >= 0.0 && along_second <= across_second) {
        return vec2(1.0, 0.0);
    }

    float third_weight = across_from * along_second - across_second * along_from;
    if (third_weight <= 0.0 && across_from >= 0.0 && across_second <= 0.0) {
        return vec2(across_from / max(across_from - across_second, 1e-30), 0.0);
    }

    vec3 from_third = from - along;
    float across_third = dot(across, from_third);
    float along_third = dot(along, from_third);
    if (along_third >= 0.0 && across_third <= along_third) {
        return vec2(0.0, 1.0);
    }

    float second_weight = across_third * along_from - across_from * along_third;
    if (second_weight <= 0.0 && along_from >= 0.0 && along_third <= 0.0) {
        return vec2(0.0, along_from / max(along_from - along_third, 1e-30));
    }

    float first_weight = across_second * along_third - across_third * along_second;
    float toward_third = along_second - across_second;
    float toward_second = across_third - along_third;
    if (first_weight <= 0.0 && toward_third >= 0.0 && toward_second >= 0.0) {
        float share = toward_third / max(toward_third + toward_second, 1e-30);
        return vec2(1.0 - share, share);
    }
    return vec2(second_weight, third_weight) / max(first_weight + second_weight + third_weight, 1e-30);
}

// The corners of a triangle in the world: the first one, and the ways from it to the others.
void voxel_find_corners(uint instance, uint triangle, out vec3 corner, out vec3 across, out vec3 along) {
    uvec4 corners = haylen_trace_corners[triangle];
    corner = haylen_trace_turn(instance, 4u, vec4(uintBitsToFloat(haylen_trace_points[corners.x].xyz), 1.0));
    across = haylen_trace_turn(instance, 4u, vec4(uintBitsToFloat(haylen_trace_points[corners.y].xyz), 1.0)) - corner;
    along = haylen_trace_turn(instance, 4u, vec4(uintBitsToFloat(haylen_trace_points[corners.z].xyz), 1.0)) - corner;
}

float voxel_reach_box(uint node, vec3 position) {
    vec3 low = uintBitsToFloat(haylen_trace_boxes[node * 2u].xyz);
    vec3 high = uintBitsToFloat(haylen_trace_boxes[node * 2u + 1u].xyz);
    return length(max(max(low - position, position - high), vec3(0.0)));
}

// The least length in the world that a length of 1 in the space of a mesh has, by the bound of Gershgorin, which is exact for an instance that no shear turns.
float voxel_least_scale(uint instance) {
    vec3 row0 = haylen_trace_row(instance, 0u).xyz;
    vec3 row1 = haylen_trace_row(instance, 1u).xyz;
    vec3 row2 = haylen_trace_row(instance, 2u).xyz;
    float first = abs(dot(row0, row1));
    float second = abs(dot(row0, row2));
    float third = abs(dot(row1, row2));
    return 1.0 / sqrt(max(dot(row0, row0) + first + second, max(dot(row1, row1) + first + third, dot(row2, row2) + second + third)));
}

// Whether the volume holds the surface, which it does for one that hides more than half of what lies behind it.
bool voxel_accepts(HaylenTraceHit hit) {
    uint material = path_find_material(hit.instance, hit.triangle);
    float straight = path_material(material, 4u).x * (1.0 - path_material(material, 2u).x);
    if ((path_records[material + kPathKind].x & kPathLeftOut) != 0u || straight > 0.5) {
        return false;
    }

    float mode = path_material(material, kPathKind).w;
    if (mode < 0.5) {
        return true;
    }

    PathPoint point;
    point.material = material;
    point.instance = hit.instance;
    point.coordinates = path_find_coordinates(hit);
    point.color = path_find_color(hit);
    float alpha = path_material(material, 7u).x > 0.5 ? path_material(material, 0u).a * point.color.a : path_base_color(point).a;
    return alpha >= (mode < 1.5 ? path_material(material, 1u).x : 0.5);
}

// Walks the trees to the surface closest to a point, no farther than the distance given. Returns whether there is one, whose distance and corners the hit holds.
bool voxel_find(vec3 center, float farthest, out HaylenTraceHit near) {
    near.distance = farthest;
    near.instance = 0u;
    near.triangle = 0u;
    near.corners = vec2(0.0);

    uint waiting[kHaylenTraceStack];
    float entries[kHaylenTraceStack];
    waiting[0] = haylen_trace_root();
    entries[0] = voxel_reach_box(waiting[0], center);
    int top = 1;

    vec3 place = center;
    float scale = 1.0;
    bool found = false;
    bool inside = false;
    int outside = 0;
    uint instance = 0u;
    // The compiler of HLSL drops the writes to the stacks of a walk whose turns end early with "continue", which then never ends, so each turn picks one of its cases instead.
    while (top > 0) {
        // The nodes of a mesh wait above the entries of the world, so the walk is back in the world once none of them is left.
        if (inside && top == outside) {
            inside = false;
            place = center;
            scale = 1.0;
        }

        --top;
        uint entry = waiting[top];
        float entered = entries[top];
        bool reaches = entered < near.distance;
        bool placed = (entry & kHaylenTraceInstance) != 0u;
        uint link = 0u;
        uint count = 0u;
        if (reaches && !placed) {
            link = haylen_trace_boxes[entry * 2u].w;
            count = haylen_trace_boxes[entry * 2u + 1u].w;
        }

        if (reaches && placed) {
            instance = entry & ~kHaylenTraceInstance;
            inside = true;
            outside = top;
            place = haylen_trace_turn(instance, 0u, vec4(center, 1.0));
            scale = voxel_least_scale(instance);
            entry = haylen_trace_places[instance * 8u + 3u].x;
            waiting[top] = entry;
            entries[top] = voxel_reach_box(entry, place) * scale;
            top += (path_instance_flags(instance) & kPathShadowOnly) == 0u ? 1 : 0;
        } else if (reaches && count == 0u) {
            // The child that lies closer goes on the stack last, so the walk takes it first.
            uint child = entry + 1u;
            float first = voxel_reach_box(child, place) * scale;
            float second = voxel_reach_box(link, place) * scale;
            bool swapped = second < first;
            waiting[top] = swapped ? child : link;
            entries[top] = swapped ? first : second;
            waiting[top + 1] = swapped ? link : child;
            entries[top + 1] = swapped ? second : first;
            top += 2;
        } else if (reaches && !inside) {
            for (uint next = 0u; next < count; ++next) {
                waiting[top] = (link + next) | kHaylenTraceInstance;
                entries[top] = entered;
                ++top;
            }
        } else if (reaches) {
            for (uint next = 0u; next < count; ++next) {
                vec3 corner;
                vec3 across;
                vec3 along;
                voxel_find_corners(instance, link + next, corner, across, along);
                HaylenTraceHit met;
                met.corners = voxel_closest(center, corner, across, along);
                met.distance = distance(center, corner + across * met.corners.x + along * met.corners.y);
                met.instance = instance;
                met.triangle = link + next;
                if (met.distance < near.distance && voxel_accepts(met)) {
                    near = met;
                    found = true;
                }
            }
        }
    }
    return found;
}

// The color and the light of the surface over the voxel, as the mean of four places around the closest one, since a voxel covers many texels.
void voxel_shade(HaylenTraceHit hit, PathPoint point, out vec3 color, out vec3 light) {
    vec3 corner;
    vec3 across;
    vec3 along;
    voxel_find_corners(hit.instance, hit.triangle, corner, across, along);
    mat3 axes = path_axes(point.face_normal);
    bool projected = path_material(point.material, 7u).x > 0.5;
    color = vec3(0.0);
    light = vec3(0.0);
    for (int part = 0; part < 4; ++part) {
        vec2 aside = (vec2(float(part & 1), float(part >> 1)) - 0.5) * 0.5 * voxel_corner.w;
        PathPoint near = point;
        if (!projected) {
            HaylenTraceHit moved = hit;
            moved.corners = voxel_closest(point.position + axes[0] * aside.x + axes[1] * aside.y, corner, across, along);
            near.coordinates = path_find_coordinates(moved);
            near.color = path_find_color(moved);
        }

        if ((path_records[point.material + kPathKind].x & kPathUnlit) != 0u) {
            light += path_base_color(near).rgb * 0.25;
        } else {
            PathMatter matter = path_find_matter(near);
            color += matter.scattered * 0.25;
            light += matter.emission * 0.25;
        }
    }

    float most = max(color.r, max(color.g, color.b));
    color *= most > kVoxelMostReflected ? kVoxelMostReflected / most : 1.0;
}

vec2 voxel_pack_light(vec3 light) {
    float most = max(light.r, max(light.g, light.b));
    if (!(most > 0.0)) {
        return vec2(0.0);
    }
    float power = clamp(ceil(log2(most)) + 2.0, 0.0, 15.0);
    vec3 parts = floor(clamp(light / exp2(power - 2.0), 0.0, 1.0) * 15.0 + 0.5);
    return vec2(parts.r * 16.0 + parts.g, parts.b * 16.0 + power) / 255.0;
}

void main() {
    ivec3 voxel = voxel_place();
    vec3 center = voxel_center(voxel);
    float size = voxel_corner.w;
    HaylenTraceHit hit;
    vec4 surface = vec4(0.0, 0.0, 0.0, 127.0 / 255.0);
    vec4 facing = vec4(0.0);
    vec4 layers = vec4(0.0);
    if (voxel_find(center, kHaylenVoxelReach * size, hit)) {
        // The way from the voxel to the surface tells the side of the surface that the voxel lies on.
        vec3 corner;
        vec3 across;
        vec3 along;
        voxel_find_corners(hit.instance, hit.triangle, corner, across, along);
        vec3 way = corner + across * hit.corners.x + along * hit.corners.y - center;
        PathPoint point = path_find_point(hit, center, way, 0.5);
        bool behind = !point.front && (path_records[point.material + kPathKind].x & kPathDoubleSided) == 0u;
        surface.a = (floor(clamp(hit.distance / (kHaylenVoxelReach * size), 0.0, 1.0) * 127.0 + 0.5) + (behind ? 128.0 : 0.0)) / 255.0;
        if (hit.distance < size) {
            vec3 color;
            vec3 light;
            voxel_shade(hit, point, color, light);
            surface.rgb = sqrt(color);
            facing = vec4(haylen_fold_normal(behind ? -point.normal : point.normal), voxel_pack_light(light));
            layers = unpackUnorm4x8(path_instance(hit.instance).w);
        }
    }

    ivec3 texel = voxel_texel(voxel);
    imageStore(voxel_surfaces, texel, surface);
    imageStore(voxel_normals, texel, facing);
    imageStore(voxel_layers, texel, layers);
}
@end

@program voxels3d_fill voxels3d_fill_cs

@cs voxels3d_light_cs
layout(local_size_x=4, local_size_y=4, local_size_z=4) in;
@include_block voxels3d_scene
@include_block haylen_path_sky3d
@include_block haylen_path_lights3d
@include_block haylen_voxels3d

uint path_seen_layers() {
    return 0xFFFFFFFFu;
}

// The layers of the instance in each voxel of the level, as the fill writes them.
layout(binding=2) uniform texture3D voxel_layers;

layout(binding=0, rgba16f) uniform writeonly image3D voxel_light;

// The places of an area of light that a voxel looks for, whose shares of the light add up.
const int kVoxelAims = 4;

// The farthest reach of the rays that gather the light around a voxel, in voxels of its level.
const float kVoxelFarthest = 256.0;

// The light that a surface takes from the lamps and the areas of light that share a layer with it, each through the shadows of the scene.
vec3 voxel_add_lamps(vec3 position, vec3 normal, uint layers) {
    vec3 sum = vec3(0.0);
    for (int index = path_lights.w; index < path_lights.y; ++index) {
        if (!path_light_shares(index, layers)) {
            continue;
        }

        float shadows = path_light(index, 4).x;
        if (path_is_area(index)) {
            for (int place = 0; place < kVoxelAims; ++place) {
                PathAim aim = path_aim_at_area(index, position, vec2(float(place & 1), float(place >> 1)) * 0.5 + 0.25);
                float facing = dot(normal, aim.direction);
                if (aim.density > 0.0 && facing > 0.0) {
                    vec3 light = path_light(index, 2).rgb * (path_area_window(index, position) * facing / (aim.density * float(kVoxelAims)));
                    vec3 reached = shadows > 0.0 && dot(light, light) > 0.0 ? path_reach(position, aim.direction, aim.distance * 0.9999, kPathSeesLamp) : vec3(1.0);
                    sum += light * mix(vec3(1.0), reached, shadows);
                }
            }
        } else {
            PathLamp lamp = path_find_lamp(index, position);
            vec3 light = lamp.light * max(dot(normal, lamp.direction), 0.0);
            if (dot(light, light) > 0.0) {
                vec3 reached = shadows > 0.0 ? path_reach(position, lamp.direction, lamp.distance, kPathSeesLamp) : vec3(1.0);
                sum += light * mix(vec3(1.0), reached, shadows);
            }
        }
    }
    return sum;
}

// The radiance of the sky and of the ambient and hemisphere lights that share a layer with a surface, along a direction.
vec3 voxel_sky(vec3 direction, uint layers) {
    vec3 sky = path_environment(direction, path_sky.z) * path_sky.x;
    for (int index = 0; index < path_lights.w; ++index) {
        if (path_light_shares(index, layers)) {
            float facing = 0.5 - 0.5 * dot(direction, path_light(index, 1).xyz);
            sky += mix(path_light(index, 3).rgb, path_light(index, 2).rgb, facing) / kPathPi;
        }
    }
    return sky;
}

// The turn of the rays of a voxel around its normal, in radians, which hashes the place of the voxel in the images, so voxels side by side look between the rays of each other.
float voxel_turn(ivec3 texel) {
    uint mixed = uint(texel.x) * 73856093u ^ uint(texel.y) * 19349663u ^ uint(texel.z) * 83492791u;
    mixed = (mixed ^ (mixed >> 13)) * 1274126177u;
    return float((mixed >> 8) & 0xFFFFu) / 65536.0 * 1.256637;
}

// The light that comes back from everything around a surface: six rays stand for the parts of its hemisphere, and the sky shines along each one that meets no surface.
vec3 voxel_gather(vec3 position, vec3 normal, float turn, uint layers) {
    float size = voxel_corner.w;
    mat3 axes = path_axes(normal);
    vec3 sum = vec3(0.0);
    for (int ray = 0; ray < 6; ++ray) {
        float angle = float(ray - 1) * 1.256637 + turn;
        vec3 direction = ray == 0 ? normal : axes * vec3(cos(angle) * 0.866025, sin(angle) * 0.866025, 0.5);
        float travelled;
        vec4 found = haylen_voxel_trace(position + normal * size, direction, size * kVoxelFarthest, travelled);
        sum += (found.a > 0.0 ? found.rgb : voxel_sky(direction, layers)) * (ray == 0 ? 0.25 : 0.15);
    }
    return sum * kPathPi;
}

vec3 voxel_unpack_light(vec2 packed) {
    vec2 bytes = floor(packed * 255.0 + 0.5);
    float red = floor(bytes.x / 16.0);
    float blue = floor(bytes.y / 16.0);
    return vec3(red, bytes.x - red * 16.0, blue) / 15.0 * exp2(bytes.y - blue * 16.0 - 2.0);
}

void main() {
    ivec3 voxel = voxel_place();
    ivec3 texel = voxel_texel(voxel);
    vec4 surface = haylen_voxel_read_surface(voxel_start.w, texel);
    float height = haylen_voxel_height(surface);
    float covered = clamp(2.0 - 2.0 * abs(height), 0.0, 1.0);
    vec4 light = vec4(0.0);
    if (covered > 0.0) {
        vec4 facing = haylen_voxel_read_normal(voxel_start.w, texel);
        vec3 normal = haylen_unfold_normal(facing.rg);
        vec3 position = voxel_center(voxel) + normal * (voxel_corner.w * (0.1 - height));
        uint layers = packUnorm4x8(texelFetch(sampler3D(voxel_layers, haylen_voxel_sampler), texel, 0));
        vec3 taken = voxel_add_lamps(position, normal, layers) + voxel_gather(position, normal, voxel_turn(texel), layers);
        vec3 sent = voxel_unpack_light(facing.ba) + surface.rgb * surface.rgb * taken / kPathPi;

        // A number past the range of floats would go around in the light of the volume for good.
        uvec3 exponents = floatBitsToUint(sent) & uvec3(0x7F800000u);
        sent = any(equal(exponents, uvec3(0x7F800000u))) ? vec3(0.0) : clamp(sent, vec3(0.0), vec3(65504.0));
        light = vec4(sent, 1.0) * covered;
    }
    imageStore(voxel_light, texel, light);
}
@end

@program voxels3d_light voxels3d_light_cs

@cs voxels3d_shrink_cs
layout(local_size_x=4, local_size_y=4, local_size_z=4) in;
@include_block voxels3d_params

layout(binding=0) uniform texture3D voxel_lit;
layout(binding=0) uniform sampler voxel_lit_sampler;
layout(binding=0, rgba16f) uniform writeonly image3D voxel_half;

// Each group shrinks one block, whose cells hold the light of no other block.
void main() {
    ivec3 corner = voxel_texel(voxel_block(int(gl_WorkGroupID.x)));
    ivec3 place = ivec3(gl_LocalInvocationID);
    vec4 sum = vec4(0.0);
    for (int part = 0; part < 8; ++part) {
        sum += texelFetch(sampler3D(voxel_lit, voxel_lit_sampler), corner + place * 2 + ivec3(part & 1, (part >> 1) & 1, part >> 2), 0);
    }
    imageStore(voxel_half, corner / 2 + place, sum * 0.125);
}
@end

@program voxels3d_shrink voxels3d_shrink_cs
