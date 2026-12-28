// A marble of glass: the view bends into the ball and marches through the ribbons that twist inside it, so the swirl lies deep in the glass and turns with the ball.
@include haylen/3d/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
    // The eye in the space of a ball with a radius of one, which the fragments march from.
    vec3 center = v.model[3].xyz;
    mat3 turn = mat3(v.model);
    float size = dot(turn[0], turn[0]);
    v.custom0.xyz = normalize(v.object_position);
    v.custom1.xyz = transpose(turn) * (v.eye - center) / size / max(length(v.object_position), 0.001);
}
@end

@block surface_fragment
layout(binding=6) uniform marble_look {
    vec4 marble_glass;
    vec4 marble_first;
    vec4 marble_second;
    vec4 marble_third;
    // The direction toward the sun and how strongly the glass gathers its light.
    vec4 marble_sun;
};

const int kSteps = 22;

// The ribbons at a point inside the ball: three bands that wind around the middle, each in its color, with their thickness in the alpha.
vec4 marble_ribbons(vec3 point) {
    float reach = length(point.xz);
    float turn = atan(point.z, point.x) + point.y * 2.6;
    float third = fract(turn / 6.2831853) * 3.0;
    float across = abs(fract(third) - 0.5) * reach * 2.0944;
    vec3 color = third < 1.0 ? marble_first.rgb : third < 2.0 ? marble_second.rgb : marble_third.rgb;
    float thick = smoothstep(0.105, 0.065, across) * smoothstep(0.66, 0.56, length(point)) * smoothstep(0.08, 0.16, reach);
    return vec4(color, thick);
}

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    vec3 normal = normalize(f.custom0.xyz);
    vec3 ray = refract(normalize(normal - f.custom1.xyz), normal, 1.0 / 1.35);
    float through = -2.0 * dot(normal, ray);
    float stride = through / float(kSteps);

    vec3 color = vec3(0.0);
    float clear = 1.0;
    vec3 point = normal + ray * stride * 0.5;
    for (int index = 0; index < kSteps; ++index) {
        vec4 ribbon = marble_ribbons(point);
        float share = 1.0 - exp(-ribbon.a * stride * 16.0);
        color += clear * share * ribbon.rgb;
        clear *= 1.0 - share;
        point += ray * stride;
    }

    // Clear glass is deep in the middle and dark at its rim, where the light crosses it at a slant.
    vec3 outward = normalize(f.face_normal);
    float facing = clamp(dot(outward, f.view_direction), 0.0, 1.0);
    float rim = pow(1.0 - facing, 3.0);
    s.base_color = color + clear * marble_glass.rgb * mix(0.30, 1.0, pow(facing, 0.7));

    // It gathers the sun on the side away from it, mirrors the bright sky from above and shows the sun as one round window of light.
    float gathered = pow(clamp(-dot(outward, marble_sun.xyz) * 0.5 + 0.5, 0.0, 1.0), 2.5);
    vec3 mirrored = reflect(-f.view_direction, outward);
    float sky = smoothstep(0.15, 0.95, mirrored.y) * 0.22 + rim * 0.55;
    float window = smoothstep(0.955, 0.970, dot(mirrored, marble_sun.xyz));
    s.emission = (color + clear * marble_glass.rgb) * gathered * marble_sun.a + vec3(0.75, 0.90, 1.0) * sky + vec3(1.0, 0.97, 0.90) * window * 1.6;
    s.roughness = 0.05;
}
@end

@variants surface3d (lit) (normal) [uv] [shadows] [occlusion] [worldeffects]
@variants surface3d (gbuffer) (normal) [uv] [motion]
@variants surface3d (caster) [uv]
