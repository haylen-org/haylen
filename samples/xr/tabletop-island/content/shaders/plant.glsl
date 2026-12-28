// What grows and stands on the island: it springs up when it is born, sways in the breeze and shrinks away when it leaves. Each copy carries the second of its birth, the second at which it leaves or 0, a seed of its own and how far it sways, and the parts with 1 in the first texture coordinate glow at night.
@include haylen/3d/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
    vec3 root = v.model[3].xyz;
    vec4 life = v.custom_data;
    float age = max(v.time - life.x, 0.0);
    float grown = 1.0 - exp(-5.0 * age) * cos(10.0 * age);
    float left = life.y > 0.0 ? 1.0 - smoothstep(0.0, 0.45, v.time - life.y) : 1.0;
    float wide = (1.0 - exp(-7.0 * age)) * left;
    vec3 reach = v.world_position - root;
    float share = clamp(v.object_position.y / 0.05, 0.0, 1.0);
    float gust = sin(v.time * 1.7 + root.x * 23.0 + root.z * 17.0) + 0.45 * sin(v.time * 3.9 + life.z * 6.28);
    vec2 sway = vec2(0.9, 0.42) * gust * share * share * life.w * 0.0024;
    v.world_position = root + vec3(reach.x * wide, reach.y * max(grown, 0.0) * left, reach.z * wide);
    v.world_position.xz += sway * left;
    v.custom0 = vec4(v.uv.x, life.z, share, 0.0);
}
@end

@block surface_fragment
layout(binding=6) uniform plant_look {
    // The light of the parts that glow, with its strength.
    vec4 plant_glow;
    vec4 plant_feel;
};

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    // Each copy takes a tone of its own, so a wood never looks stamped.
    float tone = 0.92 + 0.16 * fract(f.custom0.y * 7.31);
    s.base_color = f.color.rgb * mix(tone, 1.0, f.custom0.x);
    s.roughness = plant_feel.x;
    s.emission = f.color.rgb * plant_glow.rgb * plant_glow.a * step(0.5, f.custom0.x);
}
@end

@variants surface3d (lit) (normal) (uv) (color) [shadows] [worldeffects]
@variants surface3d (caster) (uv) (color)
@variants surface3d (stereo) (lit) (normal) (uv) (color) [shadows] [worldeffects]
@variants surface3d (stereo) (caster) (uv) (color)
