// The light of the surfaces around a view in a volume of voxels, which an effect of 3D views that asks for it with `ViewEffect3D::Needs::voxelSize` reads. The volume holds levels around the camera, each of whose voxels are twice as large as those of the level before. Every voxel tells the distance to the surface closest to it, and one near a surface also holds the normal of the surface and the light that the surface sends out, premultiplied by the share of the voxel that the surface covers.
// A stage that pastes `haylen_voxels3d` after `haylen_view3d` of `haylen/3d/view3d.glsl` takes the block `haylen_voxels` in slot 2, the light in the slots 4 to 7, the surfaces in the slots 8 to 11 and their normals in the slots 12 to 15, in the order of the levels of the volume.
@block haylen_voxel_reach3d
// The distance to a surface that a voxel tells at most, in voxels.
const float kHaylenVoxelReach = 4.0;
@end

@block haylen_voxels3d
@include_block haylen_voxel_reach3d
// The voxels of a level along each axis with the count of the levels, the number that takes a point in voxels of a level to its place in the images with the voxels in a meter, and the box in the world whose voxels hold light now with the size of a voxel in meters.
layout(binding=2) uniform haylen_voxels {
    vec4 haylen_voxel_counts;
    vec4 haylen_voxel_places[4];
    vec4 haylen_voxel_lowest[4];
    vec4 haylen_voxel_highest[4];
};

layout(binding=4) uniform texture3D haylen_voxel_light0;
layout(binding=5) uniform texture3D haylen_voxel_light1;
layout(binding=6) uniform texture3D haylen_voxel_light2;
layout(binding=7) uniform texture3D haylen_voxel_light3;
layout(binding=8) uniform texture3D haylen_voxel_surfaces0;
layout(binding=9) uniform texture3D haylen_voxel_surfaces1;
layout(binding=10) uniform texture3D haylen_voxel_surfaces2;
layout(binding=11) uniform texture3D haylen_voxel_surfaces3;
layout(binding=12) uniform texture3D haylen_voxel_normals0;
layout(binding=13) uniform texture3D haylen_voxel_normals1;
layout(binding=14) uniform texture3D haylen_voxel_normals2;
layout(binding=15) uniform texture3D haylen_voxel_normals3;
layout(binding=4) uniform sampler haylen_voxel_sampler;

// The most steps of a ray, its length over the size of the voxels that it reads at most, the shortest step and the height above a surface at which the ray meets it, in voxels, and half of the diagonal of a voxel.
const int kHaylenVoxelSteps = 128;
const float kHaylenVoxelDetail = 32.0;
const float kHaylenVoxelStep = 0.25;
const float kHaylenVoxelCorner = 0.8661;

// The light at a place of the images of a level, from 0 to 1 along each axis.
vec4 haylen_voxel_read_light(int level, vec3 place) {
    if (level == 0) {
        return textureLod(sampler3D(haylen_voxel_light0, haylen_voxel_sampler), place, 0.0);
    }
    if (level == 1) {
        return textureLod(sampler3D(haylen_voxel_light1, haylen_voxel_sampler), place, 0.0);
    }
    if (level == 2) {
        return textureLod(sampler3D(haylen_voxel_light2, haylen_voxel_sampler), place, 0.0);
    }
    return textureLod(sampler3D(haylen_voxel_light3, haylen_voxel_sampler), place, 0.0);
}

// The square root of the color of the surface closest to a voxel, with the packed distance to it.
vec4 haylen_voxel_read_surface(int level, ivec3 texel) {
    if (level == 0) {
        return texelFetch(sampler3D(haylen_voxel_surfaces0, haylen_voxel_sampler), texel, 0);
    }
    if (level == 1) {
        return texelFetch(sampler3D(haylen_voxel_surfaces1, haylen_voxel_sampler), texel, 0);
    }
    if (level == 2) {
        return texelFetch(sampler3D(haylen_voxel_surfaces2, haylen_voxel_sampler), texel, 0);
    }
    return texelFetch(sampler3D(haylen_voxel_surfaces3, haylen_voxel_sampler), texel, 0);
}

// The folded normal of a surface less than a voxel away, with the packed light that the surface sends out itself.
vec4 haylen_voxel_read_normal(int level, ivec3 texel) {
    if (level == 0) {
        return texelFetch(sampler3D(haylen_voxel_normals0, haylen_voxel_sampler), texel, 0);
    }
    if (level == 1) {
        return texelFetch(sampler3D(haylen_voxel_normals1, haylen_voxel_sampler), texel, 0);
    }
    if (level == 2) {
        return texelFetch(sampler3D(haylen_voxel_normals2, haylen_voxel_sampler), texel, 0);
    }
    return texelFetch(sampler3D(haylen_voxel_normals3, haylen_voxel_sampler), texel, 0);
}

// The distance to the surface closest to a voxel, in voxels, below 0 for a voxel behind it.
float haylen_voxel_height(vec4 surface) {
    float held = floor(surface.a * 255.0 + 0.5);
    return (held > 127.5 ? 128.0 - held : held) / 127.0 * kHaylenVoxelReach;
}

// How much of a cell around a point a level holds: 0 at the edge of its box and 1 from a few cells inside on.
float haylen_voxel_holds(int level, vec3 position, float cell) {
    vec3 edge = min(position - haylen_voxel_lowest[level].xyz, haylen_voxel_highest[level].xyz - position);
    return clamp((min(edge.x, min(edge.y, edge.z)) - 0.5 * cell) / (2.0 * cell), 0.0, 1.0);
}

// The size of the voxels of the smallest level that holds the point, or 0 where none does.
float haylen_voxel_size(vec3 position) {
    for (int level = 0; level < int(haylen_voxel_counts.w); ++level) {
        float size = haylen_voxel_lowest[level].w;
        if (haylen_voxel_holds(level, position, size) > 0.0) {
            return size;
        }
    }
    return 0.0;
}

// The smallest level that holds a point and whose voxels are not too small for the way that a ray came, or the count of the levels where none does. The point keeps two voxels to the edge of the level, past which the light of a surface would mix with that of the other side of the images.
int haylen_voxel_find_level(vec3 position, float travelled) {
    int count = int(haylen_voxel_counts.w);
    for (int level = 0; level < count; ++level) {
        float size = haylen_voxel_lowest[level].w;
        if ((size * kHaylenVoxelDetail >= travelled || level + 1 == count) && haylen_voxel_holds(level, position, size * 4.0) > 0.0) {
            return level;
        }
    }
    return count;
}

// The light of the first surface along a ray, a radiance, with 1 in its alpha, or nothing where the ray meets no surface up to the farthest distance or leaves the volume. The way that the ray travelled is the distance to the surface, below 0 where the ray came to its back, which is dark, and the farthest distance where it met none.
// A step never goes farther than the closest surface, so no ray passes through a wall that the voxels hold, and near a surface the ray follows the plane that the voxel holds of it. The images repeat along every axis, so a level that goes along with the camera keeps its voxels in their places.
vec4 haylen_voxel_trace(vec3 origin, vec3 direction, float farthest, out float travelled) {
    travelled = 0.0;
    for (int count = 0; count < kHaylenVoxelSteps; ++count) {
        vec3 position = origin + direction * travelled;
        int level = haylen_voxel_find_level(position, travelled);
        if (travelled >= farthest || level >= int(haylen_voxel_counts.w)) {
            travelled = farthest;
            return vec4(0.0);
        }

        float size = haylen_voxel_lowest[level].w;
        vec3 place = position * haylen_voxel_places[level].w + haylen_voxel_places[level].xyz;
        vec3 voxel = floor(place);
        ivec3 texel = ivec3(voxel - haylen_voxel_counts.xyz * floor(voxel / haylen_voxel_counts.xyz));
        float reach = haylen_voxel_height(haylen_voxel_read_surface(level, texel));
        if (abs(reach) >= 1.0) {
            travelled += max(abs(reach) - kHaylenVoxelCorner, kHaylenVoxelStep) * size;
            continue;
        }

        vec3 normal = haylen_unfold_normal(haylen_voxel_read_normal(level, texel).rg);
        float height = dot(normal, place - voxel - 0.5) + reach;
        float along = dot(normal, direction);
        if (along < 0.0 && height <= kHaylenVoxelStep && height > -2.0 * kHaylenVoxelStep) {
            // The light half a cell in front of the surface mixes only cells that the surface itself covers, wherever its plane lies between their middles.
            float ahead = clamp(height / -along, 0.0, 1.0);
            float cell = haylen_voxel_counts.x / float(textureSize(sampler3D(haylen_voxel_light0, haylen_voxel_sampler), 0).x);
            vec4 light = haylen_voxel_read_light(level, (place + direction * ahead + normal * (0.5 * cell)) / haylen_voxel_counts.xyz);
            travelled += ahead * size;
            return vec4(light.a > 0.001 ? light.rgb / light.a : vec3(0.0), 1.0);
        }
        if (along > 0.0 && height < 0.0 && height >= -kHaylenVoxelStep) {
            travelled = -max(travelled, 0.001);
            return vec4(0.0, 0.0, 0.0, 1.0);
        }
        travelled += max(abs(height) * 0.5, kHaylenVoxelStep) * size;
    }

    // A ray that creeps along a surface until its last step sees nothing.
    return vec4(0.0, 0.0, 0.0, 1.0);
}
@end
