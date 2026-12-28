// The light in the gate at the end of a course: a disc of rays and rings that turn, brighter once the marble may pass.
@include haylen/3d/surface3d.glsl
@include library/noise.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
@include_block isles_noise

layout(binding=6) uniform portal_look {
    vec4 portal_inner;
    vec4 portal_outer;
};

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    vec2 point = f.uv * 2.0 - 1.0;
    float reach = length(point);
    float turn = atan(point.y, point.x);
    float swirl = isles_noise(vec2(turn * 1.9099 + reach * 3.0 - f.time * 0.9, reach * 4.0 - f.time * 1.6));
    float arms = 0.5 + 0.5 * sin(turn * 5.0 + reach * 7.0 - f.time * 2.4);
    float light = 0.55 + 0.45 * smoothstep(0.35, 0.75, arms + swirl * 0.35);
    float rim = smoothstep(0.62, 0.98, reach);
    s.base_color = vec3(0.0);
    s.emission = mix(portal_inner.rgb, portal_outer.rgb, smoothstep(0.1, 0.9, reach)) * (light + rim * 0.9) * portal_inner.a;
    s.alpha = smoothstep(1.0, 0.94, reach) * mix(0.42, 0.92, max(rim, light * 0.7));
}
@end

@variants surface3d (lit) (normal) (uv) [shadows] [occlusion] [worldeffects]
