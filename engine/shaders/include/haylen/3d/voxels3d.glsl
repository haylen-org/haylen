// The light of the surfaces around a view in a volume of voxels, which an effect of 3D views that asks for it with `ViewEffect3D::Needs::voxelSize` reads. The volume holds levels around the camera, each of whose voxels are twice as large as those of the level before, and every voxel near a surface holds the light that the surface sends out, premultiplied by the share of the voxel that the surface covers.
// A stage that pastes `haylen_voxels3d` takes the block `haylen_voxels` in slot 2, the smaller levels of the light in the slots 4 to 7 and the light itself in the slots 8 to 11, in the order of the levels of the volume. A stage that defines `HAYLEN_VOXELS_SMALLER` before it reads the smaller levels alone.
@block haylen_voxels3d
// The voxels of a level along each axis with the count of the levels, the number that takes a point in voxels of a level to its place in the images with the voxels in a meter, and the box in the world whose voxels hold light now with the size of a voxel in meters.
layout(binding=2) uniform haylen_voxels {
    vec4 haylen_voxel_counts;
    vec4 haylen_voxel_places[4];
    vec4 haylen_voxel_lowest[4];
    vec4 haylen_voxel_highest[4];
};

layout(binding=4) uniform texture3D haylen_voxel_smaller0;
layout(binding=5) uniform texture3D haylen_voxel_smaller1;
layout(binding=6) uniform texture3D haylen_voxel_smaller2;
layout(binding=7) uniform texture3D haylen_voxel_smaller3;
layout(binding=4) uniform sampler haylen_voxel_sampler;
#ifndef HAYLEN_VOXELS_SMALLER
layout(binding=8) uniform texture3D haylen_voxel_light0;
layout(binding=9) uniform texture3D haylen_voxel_light1;
layout(binding=10) uniform texture3D haylen_voxel_light2;
layout(binding=11) uniform texture3D haylen_voxel_light3;
#endif

// The smallest cells of the smaller levels cover two voxels along each axis, and the largest ones eight.
const float kHaylenVoxelMips = 3.0;

// The most steps of a cone.
const int kHaylenVoxelSteps = 80;

vec4 haylen_voxel_read_smaller(int level, vec3 place, float mip) {
    if (level == 0) {
        return textureLod(sampler3D(haylen_voxel_smaller0, haylen_voxel_sampler), place, mip);
    }
    if (level == 1) {
        return textureLod(sampler3D(haylen_voxel_smaller1, haylen_voxel_sampler), place, mip);
    }
    if (level == 2) {
        return textureLod(sampler3D(haylen_voxel_smaller2, haylen_voxel_sampler), place, mip);
    }
    return textureLod(sampler3D(haylen_voxel_smaller3, haylen_voxel_sampler), place, mip);
}

#ifndef HAYLEN_VOXELS_SMALLER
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
#endif

// The light of a level in cells of `exp2(mip)` voxels, whose images repeat along every axis, so a level that goes along with the camera keeps its voxels in their places.
vec4 haylen_voxel_read(int level, vec3 position, float mip) {
    vec3 place = (position * haylen_voxel_places[level].w + haylen_voxel_places[level].xyz) / haylen_voxel_counts.xyz;
#ifdef HAYLEN_VOXELS_SMALLER
    return haylen_voxel_read_smaller(level, place, max(mip - 1.0, 0.0));
#else
    if (mip >= 1.0) {
        return haylen_voxel_read_smaller(level, place, mip - 1.0);
    }
    vec4 whole = haylen_voxel_read_light(level, place);
    return mip > 0.0 ? mix(whole, haylen_voxel_read_smaller(level, place, 0.0), mip) : whole;
#endif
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

// The light in a cell of a width around a point with the share that surfaces cover of it, from the smallest level that holds it, which fades into the next one near its edge. The size of the cell that answers is 0 where no level holds the point.
vec4 haylen_voxel_light(vec3 position, float width, out float cell) {
    vec4 sum = vec4(0.0);
    float left = 1.0;
    cell = 0.0;
    int count = int(haylen_voxel_counts.w);
    for (int level = 0; level < count && left > 0.01; ++level) {
        float size = haylen_voxel_lowest[level].w;
        float mip = max(log2(width / size), 0.0);
        if (mip <= kHaylenVoxelMips || level + 1 == count) {
            mip = min(mip, kHaylenVoxelMips);
            float taken = size * exp2(mip);
            float share = left * haylen_voxel_holds(level, position, taken);
            if (share > 0.0) {
                sum += haylen_voxel_read(level, position, mip) * share;
                cell = cell > 0.0 ? cell : taken;
                left -= share;
            }
        }
    }
    return sum;
}

// The light that comes back along a cone from an origin, premultiplied by the share of the cone that surfaces cover, in its alpha. The cone starts at a distance, widens by the slope, its width over its length, and ends at the farthest distance, where surfaces cover all of it or where the volume ends. The light is a radiance, and never more than the brightest light that the volume holds.
vec4 haylen_voxel_cone(vec3 origin, vec3 direction, float slope, float start, float farthest) {
    vec4 gathered = vec4(0.0);
    float travelled = start;
    for (int count = 0; count < kHaylenVoxelSteps && travelled < farthest && gathered.a < 0.98; ++count) {
        float cell;
        vec4 found = haylen_voxel_light(origin + direction * travelled, max(slope * travelled, haylen_voxel_lowest[0].w), cell);
        if (cell <= 0.0) {
            break;
        }
        gathered += found * (1.0 - gathered.a);
        travelled += cell * 0.5;
    }
    return gathered;
}
@end
