@include haylen/output.glsl

@feature lit HAYLEN_LIT
@feature litcolors HAYLEN_LIT HAYLEN_LIT_COLORS

@vs metaball_vs
layout(binding=0) uniform metaball_vs_params {
    mat4 view_projection;
    // Area: the world rectangle the surface can cover, xy its top-left corner and zw its size.
    vec4 area;
    // The place of a world point in the image of its field: xyz of each row turn, scale and move the point into one axis of the image, and w of the first is 1 when the blend mode of the draw expects colors premultiplied by their alpha.
    vec4 field_x;
    vec4 field_y;
};

in vec2 corner;
out vec2 field_uv;
flat out float haylen_output_premultiply;
out vec2 haylen_output_point;

void main() {
    haylen_output_premultiply = field_x.w;
    haylen_output_point = area.xy + corner * area.zw;
    gl_Position = view_projection * vec4(haylen_output_point, 0.0, 1.0);
    vec3 point = vec3(haylen_output_point, 1.0);
    field_uv = vec2(dot(field_x.xyz, point), dot(field_y.xyz, point));
}
@end

@fs metaball_fs
layout(binding=1) uniform metaball_fs_params {
    vec4 fill;
    vec4 outline_color;
    // Levels: x is the threshold and y the outline width, both in field units.
    vec4 levels;
};
layout(binding=0) uniform texture2D field_texture;
layout(binding=0) uniform sampler field_sampler;

in vec2 field_uv;

@include_block haylen_output

// The field holds the sum of the soft circles, and the surface is where it reaches the threshold, with the outline in the band just above it.
void main() {
    float value = texture(sampler2D(field_texture, field_sampler), field_uv).r;
    float edge = max(fwidth(value) * 0.75, 0.0001);
    float inside = smoothstep(levels.x - edge, levels.x + edge, value);
    float body = levels.y > 0.0 ? smoothstep(levels.x + levels.y - edge, levels.x + levels.y + edge, value) : 1.0;
    vec4 surface = mix(outline_color, fill, body);
    haylen_output(vec4(surface.rgb, surface.a * inside));
}
@end

@program metaball metaball_vs metaball_fs
@variants metaball [lit|litcolors]
