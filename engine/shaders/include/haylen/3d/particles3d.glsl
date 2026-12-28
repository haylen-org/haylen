// The particle contract of 3D on the surface contract of `haylen/3d/surface3d.glsl`, which the particles of the engine and the surface shaders of particles of an app or a plugin include: each copy of a batch of a quad from -0.5 to 0.5 along `x` and `y` is one particle at the origin of its copy, with its width in the length of the first axis of its matrix, its height in the length of the second one and its color in the tint. The whole part of the first number of its custom data is its facing: 0 turns the quad to the camera and around the line of sight by the first axis, 1 stretches it along the first axis and turns it around that axis toward the camera, 2 lays it flat along both axes, and 3 stands it upright, turned around `y` toward the camera and within its plane by the first axis. The rest of that number and the second one are the corner of its frame in the texture, and the last two the size of the frame, where a size of 0 takes the whole texture. A source pastes `haylen_particle3d_vertex` into its `surface_vertex` block, calls `haylen_particle_billboard` from its vertex hook and gives each point its color and its additive share in its surface hook, and the library declares the variants of particles, lit or unlit, soft or with hard edges, in the views with the soft filters of the shadows of their lights, the revealage of weighted transparency, the mask of outlines and the shadow maps with the moments of the variance filters, while blended particles cast into the transmittance map of the shadows and draw with the variants of `additive` in a view whose camera clears only its depth. Particles in the views of two eyes that a pass of two views draws at once take every variant of the views, soft and `additive` ones among them, of the revealage, of the mask of their outlines and of the casters of their planar shadows again with `stereo`.
@include haylen/3d/surface3d.glsl

@block haylen_particle3d_vertex
// Places a corner of the quad of a particle by its facing, turns its normal to its lit side and gives it the texture coordinates of its frame, which run down the quad.
void haylen_particle_billboard(inout HaylenVertex v) {
    vec3 center = v.model[3].xyz;
    vec3 toward = haylen_toward_camera(center);
    vec2 size = vec2(length(v.model[0].xyz), length(v.model[1].xyz));
    vec3 first = v.model[0].xyz / max(size.x, 1e-12);
    vec2 corner = v.object_position.xy * size;

    // The directions along the width and the height of the quad, which the turn of a particle that faces the camera or stands upright then turns within their plane.
    vec3 right = v.right;
    vec3 up = v.up;
    vec2 turn = size.x > 0.0 ? first.xy : vec2(1.0, 0.0);
    float facing = floor(v.custom_data.x);
    if (facing == 1.0) {
        // A stretched quad that points at the camera has no side to turn, so it keeps the one of its matrix.
        vec3 across = cross(toward, first);
        float across_squared = dot(across, across);
        right = first;
        up = across_squared > 1e-12 ? across * inversesqrt(across_squared) : v.model[1].xyz / max(size.y, 1e-12);
        turn = vec2(1.0, 0.0);
    } else if (facing == 2.0) {
        right = first;
        up = v.model[1].xyz / max(size.y, 1e-12);
        turn = vec2(1.0, 0.0);
    } else if (facing == 3.0) {
        vec2 flat_toward = toward.xz;
        float flat_squared = dot(flat_toward, flat_toward);
        right = flat_squared > 1e-12 ? vec3(flat_toward.y, 0.0, -flat_toward.x) * inversesqrt(flat_squared) : v.right;
        up = vec3(0.0, 1.0, 0.0);
    }

    vec2 turned = vec2(turn.x * corner.x - turn.y * corner.y, turn.y * corner.x + turn.x * corner.y);
    v.world_position = center + right * turned.x + up * turned.y;
    v.world_normal = facing == 0.0 && dot(toward, toward) > 1e-8 ? normalize(toward) : cross(right, up);

    vec2 frame_size = v.custom_data.z > 0.0 ? v.custom_data.zw : vec2(1.0);
    vec2 frame_corner = vec2(v.custom_data.x - facing, v.custom_data.y);
    v.uv = frame_corner + (v.object_position.xy * vec2(1.0, -1.0) + 0.5) * frame_size;
}
@end

@variants surface3d (lit) (normal) (uv) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [soft|mask] [logdepth] [worldeffects]
@variants surface3d (lit) (normal) (uv) (shadows) [pcss] [moments] [occlusion] [soft|mask] [logdepth] (lampshadows)
@variants surface3d (uv) [soft|mask] [logdepth] [worldeffects]
@variants surface3d (additive) (lit) (normal) (uv) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [soft] [logdepth]
@variants surface3d (additive) (uv) [soft] [logdepth]
@variants surface3d (reveal) (uv) [logdepth]
@variants surface3d (caster) (uv) [mask] [depthmoments]
@variants surface3d (caster) (transmittance) (uv)
@variants surface3d (outline) (uv) [mask] [logdepth]
@variants surface3d (stereo) (lit) (normal) (uv) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [soft|mask] [logdepth] [worldeffects]
@variants surface3d (stereo) (lit) (normal) (uv) (shadows) [pcss] [moments] [occlusion] [soft|mask] [logdepth] (lampshadows)
@variants surface3d (stereo) (uv) [soft|mask] [logdepth] [worldeffects]
@variants surface3d (stereo) (caster) (uv) [mask]
@variants surface3d (stereo) (outline) (uv) [mask] [logdepth]
@variants surface3d (stereo) (additive) (lit) (normal) (uv) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [soft] [logdepth]
@variants surface3d (stereo) (additive) (uv) [soft] [logdepth]
@variants surface3d (stereo) (reveal) (uv) [logdepth]
