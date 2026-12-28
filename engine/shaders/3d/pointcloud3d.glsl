// The surface of the point clouds of `graphics3d::PointCloud3D` on the surface contract of `haylen/3d/surface3d.glsl`. Each instance is a node of the octree of the cloud, which `PointCloudBody3D` places by its cube, and each point of it is a quad that faces the camera, as wide as the gap to the points around it, so the cloud closes where the nodes below leave no gaps and stays open nowhere. The points stand in the pages of `PointPool3D` and the nodes in the table of `PointCloudBody3D`.
@include haylen/3d/surface3d.glsl
@include haylen/3d/pixelstep3d.glsl

@block surface_vertex
@include_block haylen_pixel_step3d
@include_block haylen_srgb

// The size of the points in points of the screen, or 0 for another size, and the width of a point as a share of the gap between the points around it.
layout(binding=1) uniform pointcloud3d_shape {
    vec4 point_cloud_shape;
};

// The points of the nodes in blocks of 64 by 24 texels, 16 side by side, each point as three texels one under the other: its place in the cube of its node along `x` and `y` in two bytes each, along `z` with its normal, and its color in sRGB with its alpha.
layout(binding=0) uniform texture2D point_cloud_points;
layout(binding=0) uniform sampler point_cloud_points_sampler;

// The nodes in rows of 2048 texels, the root first and then 8 for each node with children: the octants whose child draws, how many times the gap between the points of the node halves from the size of its cube, in the low 5 bits, and the place of the node among those with children, its high bits in the other 3 and its low bits in two bytes, the lower one first.
layout(binding=1) uniform texture2D point_cloud_nodes;
layout(binding=1) uniform sampler point_cloud_nodes_sampler;

ivec4 pointcloud3d_node(int place) {
    return ivec4(texelFetch(sampler2D(point_cloud_nodes, point_cloud_nodes_sampler), ivec2(place & 2047, place >> 11), 0) * 255.0 + 0.5);
}

// The gap to the points around a place in the cube of the node, as a share of the size of the cube, which the deepest node that draws there gives.
float pointcloud3d_gap(int node, vec3 place) {
    float size = 1.0;
    ivec4 texel = pointcloud3d_node(node);
    for (int depth = 0; depth < 17; ++depth) {
        ivec3 side = ivec3(step(vec3(0.5), place));
        int octant = side.x + side.y * 2 + side.z * 4;
        if (((texel.x >> octant) & 1) == 0) {
            break;
        }

        int rank = ((texel.y >> 5) << 16) | (texel.w << 8) | texel.z;
        texel = pointcloud3d_node(1 + rank * 8 + octant);
        place = place * 2.0 - vec3(side);
        size *= 0.5;
    }

    return size * exp2(-float(texel.y & 31));
}

// A normal folded into the square of an octahedron, each side in 254 steps of a byte around 127.
vec3 pointcloud3d_normal(vec2 bytes) {
    vec2 square = (bytes * 255.0 - 127.0) / 127.0;
    vec3 normal = vec3(square, 1.0 - abs(square.x) - abs(square.y));
    float fold = max(-normal.z, 0.0);
    normal.x += normal.x >= 0.0 ? -fold : fold;
    normal.y += normal.y >= 0.0 ? -fold : fold;
    return normalize(normal);
}

// The custom data of a node holds its first block among those of its texture, its place in the table, its count of points, and the size of its points as a share of its cube, or 0 for points as wide as their gaps.
void haylen_vertex(inout HaylenVertex v) {
    int point = gl_VertexIndex >> 2;
    int corner = gl_VertexIndex & 3;
    v.world_position = v.model[3].xyz;
    if (point >= int(v.custom_data.z)) {
        return;
    }

    int block = int(v.custom_data.x) + (point >> 9);
    ivec2 texel = ivec2(((block & 15) << 6) + (point & 63), (block >> 4) * 24 + ((point >> 6) & 7) * 3);
    vec4 plane = texelFetch(sampler2D(point_cloud_points, point_cloud_points_sampler), texel, 0);
    vec4 height = texelFetch(sampler2D(point_cloud_points, point_cloud_points_sampler), texel + ivec2(0, 1), 0);
    vec4 color = texelFetch(sampler2D(point_cloud_points, point_cloud_points_sampler), texel + ivec2(0, 2), 0);
    vec2 steps = vec2(65280.0, 255.0) / 65535.0;
    vec3 place = vec3(dot(plane.xy, steps), dot(plane.zw, steps), dot(height.xy, steps));
    v.world_position = (v.model * vec4(place, 1.0)).xyz;

    // A point that the cloud lets through draws nothing, and neither does one behind the camera.
    vec3 step_x;
    vec3 step_y;
    float meter_pixels;
    if (color.a * v.tint.a < 0.5 || !haylen_pixel_steps(v.world_position, v.previous, step_x, step_y, meter_pixels)) {
        return;
    }

    float diameter = point_cloud_shape.x * haylen_view_pixels.z;
    if (point_cloud_shape.x <= 0.0) {
        float share = v.custom_data.w > 0.0 ? v.custom_data.w : pointcloud3d_gap(int(v.custom_data.y), place) * point_cloud_shape.y;
        diameter = share * haylen_instance_scale(v.model) * meter_pixels;
    }

    float half_size = max(diameter, 1.0) * 0.5;
    vec2 offset = vec2((corner & 1) != 0 ? half_size : -half_size, (corner & 2) != 0 ? half_size : -half_size);

    // The surface of a scan has no back, so a normal that points away from the camera turns around.
    vec3 normal = vec3(0.0);
    if (height.z + height.w > 0.0) {
        normal = normalize(v.normal_matrix * pointcloud3d_normal(height.zw));
        normal = dot(normal, haylen_toward_camera(v.world_position)) < 0.0 ? -normal : normal;
    }

    v.world_position += step_x * offset.x + step_y * offset.y;
    v.color = vec4(haylen_decode_srgb(color.rgb), 1.0);
    v.custom0 = vec4(offset, half_size, 0.0);
    v.custom1 = vec4(normal, 0.0);
}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = f.color.rgb;
    s.roughness = 1.0;

    // Round points take the variants of `mask`, whose cutoff of one half runs along their edge, and the alpha of the cloud picks the points that draw and never how wide they are.
    s.alpha = 1.0;
#ifdef HAYLEN_MASK
    float inside = f.custom0.z - length(f.custom0.xy) + 0.5;

    // The points that meet in a pixel cover the same samples by their edges, so a pixel fills only where one point covers all of it. The points of up to about nine pixels keep the more of the corners of their square the smaller they are, which closes the cloud without a point wider than its square, and larger ones overlap by more than their edges.
    if (haylen_draw_settings.z > 1.5 && haylen_draw_settings.z < 2.5) {
        inside += max(1.35 - 0.285 * f.custom0.z, 0.0);
    }

    s.alpha = inside / f.tint.a;
#endif
    if (dot(f.custom1.xyz, f.custom1.xyz) > 0.0) {
        s.normal = normalize(f.custom1.xyz);
    }
}
@end

// A cloud is opaque, round by its mask or square, lit where its points have normals or unlit, in the views with the soft filters of the shadows of their lights, the G-buffer, the mask of outlines, which a pick draws too, and the shadow maps with the moments of the variance filters. A cloud in the views of two eyes that a pass of two views draws at once takes them again with `stereo`.
@variants surface3d (lit) (color) [mask] [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth] [worldeffects]
@variants surface3d (lit) (color) [mask] (shadows) [pcss] [moments] [occlusion] [logdepth] (lampshadows)
@variants surface3d (color) [mask] [logdepth] [worldeffects]
@variants surface3d (gbuffer) (color) [mask] [motion] [logdepth]
@variants surface3d (caster) (color) [mask] [depthmoments]
@variants surface3d (outline) (color) [mask] [logdepth]
@variants surface3d (stereo) (lit) (color) [mask] [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth] [worldeffects]
@variants surface3d (stereo) (lit) (color) [mask] (shadows) [pcss] [moments] [occlusion] [logdepth] (lampshadows)
@variants surface3d (stereo) (color) [mask] [logdepth] [worldeffects]
@variants surface3d (stereo) (gbuffer) (color) [mask] [motion] [logdepth]
@variants surface3d (stereo) (caster) (color) [mask]
@variants surface3d (stereo) (outline) (color) [mask] [logdepth]
