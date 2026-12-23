// A raw shader of the image tests of 3D whose vertices stand where a state of a simulation says: the texel of each vertex, its first texture coordinate, holds the place of its square in meters.
@include haylen/3d/raw3d.glsl

@vs states_vs
@include_block haylen_raw3d_vertex

@sample_type places unfilterable_float
layout(binding=0) uniform texture2D places;
@sampler_type places_sampler nonfiltering
layout(binding=0) uniform sampler places_sampler;

in vec3 position;
in vec2 uv0;

out vec3 states_world_position;

void main() {
    vec3 place = texelFetch(sampler2D(places, places_sampler), ivec2(uv0), 0).xyz;
    states_world_position = (haylen_raw_model() * vec4(position + place, 1.0)).xyz;
    gl_Position = haylen_raw_clip(states_world_position, states_world_position);
}
@end

@fs states_fs
@include_block haylen_raw3d_fragment

in vec3 states_world_position;

void main() {
    haylen_raw_write(vec4(1.0), states_world_position, states_world_position);
}
@end

@program raw3d states_vs states_fs

@variants raw3d [mask]
