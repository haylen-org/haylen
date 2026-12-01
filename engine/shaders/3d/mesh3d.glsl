// The forward program of the meshes of 3D, which draws a surface in linear light, times the exposure of its view, into the color image of the view. The renderer compiles it with `HAYLEN_UV` for a base color texture, `HAYLEN_COLOR` for the colors of the vertices, `HAYLEN_MASK` for a surface that draws only where its alpha reaches the cutoff of its material, `HAYLEN_LIT` for a surface that reflects the lights of its view by the metallic and roughness model of glTF, and `HAYLEN_NORMAL` for a lit mesh with normals, while a lit mesh without them takes the normal of each face.
@vs mesh3d_vs
layout(binding=0) uniform mesh3d_view {
    mat4 view_projection;
};

// The block of the instance, which the renderer keeps for every instance of a world in a uniform buffer and binds at the place of the instance: its world matrix, the inverse transpose of that matrix, which turns normals, and its tint in linear light.
layout(binding=1) uniform mesh3d_instance {
    mat4 model;
    mat4 normal_model;
    vec4 tint;
};

in vec3 position;
#ifdef HAYLEN_NORMAL
in vec3 normal;
out vec3 world_normal;
#endif
#ifdef HAYLEN_LIT
out vec3 world_position;
#endif
#ifdef HAYLEN_UV
in vec2 uv0;
out vec2 uv;
#endif
#ifdef HAYLEN_COLOR
in vec4 color;
out vec4 vertex_color;
#endif
flat out vec4 instance_tint;

void main() {
    vec4 world = model * vec4(position, 1.0);
    gl_Position = view_projection * world;
#ifdef HAYLEN_LIT
    world_position = world.xyz;
#endif
#ifdef HAYLEN_NORMAL
    world_normal = (normal_model * vec4(normal, 0.0)).xyz;
#endif
#ifdef HAYLEN_UV
    uv = uv0;
#endif
#ifdef HAYLEN_COLOR
    vertex_color = color;
#endif
    instance_tint = tint;
}
@end

@fs mesh3d_fs
// The base color in linear light, which the renderer decodes from the sRGB of the material, the settings: the alpha cutoff, 1 when the base color texture holds sRGB values that the sampler does not decode, and 1 when the surface blends, while every other surface draws with an alpha of 1, and the metallic share and the roughness of the surface.
layout(binding=2) uniform mesh3d_material {
    vec4 base_color;
    vec4 material_settings;
    vec4 surface;
};

// The lights of the view, at most 16, which match `kMaxViewLights` of the renderer: the position of the camera and the exposure of the view, the count of the lights, and for each light its position and range, the direction its light travels and its type, its linear color times its intensity, and the cosine of the outer angle of a spot with the scale of its fade, or the linear ground color of a hemisphere times its intensity.
layout(binding=3) uniform mesh3d_lights {
    vec4 eye;
    vec4 light_counts;
    vec4 light_positions[16];
    vec4 light_directions[16];
    vec4 light_colors[16];
    vec4 light_extras[16];
};

#ifdef HAYLEN_UV
layout(binding=0) uniform texture2D base_color_texture;
layout(binding=0) uniform sampler base_color_sampler;
in vec2 uv;
#endif
#ifdef HAYLEN_COLOR
in vec4 vertex_color;
#endif
#ifdef HAYLEN_NORMAL
in vec3 world_normal;
#endif
#ifdef HAYLEN_LIT
in vec3 world_position;
#endif
flat in vec4 instance_tint;

out vec4 frag_color;

vec3 decode_srgb(vec3 encoded) {
    vec3 low = encoded / 12.92;
    vec3 high = pow((encoded + 0.055) / 1.055, vec3(2.4));
    return mix(high, low, vec3(lessThanEqual(encoded, vec3(0.04045))));
}

#ifdef HAYLEN_LIT
const float kPi = 3.14159265;

// A perfect mirror would reflect a light of no size as a point of endless brightness, so the highlight keeps the width of a roughness of about 0.045.
const float kMinAlpha = 0.002;

float distribution_ggx(float n_dot_h, float alpha) {
    float alpha2 = alpha * alpha;
    float spread = n_dot_h * n_dot_h * (alpha2 - 1.0) + 1.0;
    return alpha2 / (kPi * spread * spread);
}

// The visibility term of Smith, correlated by height, which holds the denominator of the specular reflection.
float visibility_smith(float n_dot_l, float n_dot_v, float alpha) {
    float alpha2 = alpha * alpha;
    float view_term = n_dot_l * sqrt(n_dot_v * n_dot_v * (1.0 - alpha2) + alpha2);
    float light_term = n_dot_v * sqrt(n_dot_l * n_dot_l * (1.0 - alpha2) + alpha2);
    return 0.5 / (view_term + light_term);
}

vec3 fresnel_schlick(vec3 f0, float v_dot_h) {
    float grazing = 1.0 - v_dot_h;
    float grazing2 = grazing * grazing;
    return f0 + (1.0 - f0) * (grazing2 * grazing2 * grazing);
}

// The light that the surface sends toward the eye for each lux that reaches it along `l`: the diffuse share of Lambert that the Fresnel reflection leaves, and the specular reflection of GGX.
vec3 reflect_light(vec3 n, vec3 v, vec3 l, vec3 diffuse_color, vec3 f0, float alpha) {
    float n_dot_l = dot(n, l);
    if (n_dot_l <= 0.0) {
        return vec3(0.0);
    }

    vec3 h = normalize(l + v);
    float n_dot_v = max(dot(n, v), 0.0001);
    float n_dot_h = max(dot(n, h), 0.0);
    float v_dot_h = max(dot(v, h), 0.0);
    vec3 fresnel = fresnel_schlick(f0, v_dot_h);
    vec3 diffuse = (1.0 - fresnel) * diffuse_color / kPi;
    vec3 specular = fresnel * (distribution_ggx(n_dot_h, alpha) * visibility_smith(n_dot_l, n_dot_v, alpha));
    return (diffuse + specular) * n_dot_l;
}

// A point or spot light fades with the square of its distance, as glTF asks, and to 0 at its range, smoothly enough that no edge shows.
float fade_with_distance(float distance, float range) {
    float ratio = distance / range;
    float ratio2 = ratio * ratio;
    float window = clamp(1.0 - ratio2 * ratio2, 0.0, 1.0);
    return window * window / max(distance * distance, 0.0001);
}

vec3 light_surface(vec3 n, vec3 v, vec3 p, vec3 base, float metallic, float roughness) {
    vec3 diffuse_color = base * (1.0 - metallic);
    vec3 f0 = mix(vec3(0.04), base, metallic);
    float alpha = max(roughness * roughness, kMinAlpha);
    vec3 result = vec3(0.0);
    int count = int(light_counts.x + 0.5);

    for (int index = 0; index < 16; ++index) {
        if (index >= count) {
            break;
        }

        vec4 direction = light_directions[index];
        vec3 color = light_colors[index].rgb;
        int type = int(direction.w + 0.5);
        if (type == 0) {
            result += reflect_light(n, v, -direction.xyz, diffuse_color, f0, alpha) * color;
        } else if (type == 3) {
            result += diffuse_color / kPi * color;
        } else if (type == 4) {
            float sky = 0.5 - 0.5 * dot(n, direction.xyz);
            result += diffuse_color / kPi * mix(light_extras[index].rgb, color, sky);
        } else {
            vec4 place = light_positions[index];
            vec3 to_light = place.xyz - p;
            float distance = length(to_light);
            vec3 l = to_light / max(distance, 0.0001);
            float fade = fade_with_distance(distance, place.w);
            if (type == 2) {
                vec4 cone = light_extras[index];
                float along = clamp((dot(-l, direction.xyz) - cone.x) * cone.y, 0.0, 1.0);
                fade *= along * along;
            }
            result += reflect_light(n, v, l, diffuse_color, f0, alpha) * (color * fade);
        }
    }

    return result;
}
#endif

void main() {
    vec4 result = base_color * instance_tint;
#ifdef HAYLEN_UV
    vec4 texel = texture(sampler2D(base_color_texture, base_color_sampler), uv);
    if (material_settings.y > 0.5) {
        texel.rgb = decode_srgb(texel.rgb);
    }
    result *= texel;
#endif
#ifdef HAYLEN_COLOR
    result *= vertex_color;
#endif
#ifdef HAYLEN_MASK
    if (result.a < material_settings.x) {
        discard;
    }
#endif
#ifdef HAYLEN_LIT
    vec3 v = normalize(eye.xyz - world_position);
#ifdef HAYLEN_NORMAL
    // The back face of a surface drawn from both sides faces the other way.
    vec3 n = normalize(world_normal);
    if (!gl_FrontFacing) {
        n = -n;
    }
#else
    // A mesh without normals takes the normal of each face, turned toward the eye, since the eye sees the side of a face that it draws.
    vec3 n = normalize(cross(dFdx(world_position), dFdy(world_position)));
    if (dot(n, v) < 0.0) {
        n = -n;
    }
#endif
    result.rgb = light_surface(n, v, world_position, result.rgb, surface.x, surface.y);
#endif
    if (material_settings.z < 0.5) {
        result.a = 1.0;
    }
    // Blended surfaces draw premultiplied by their alpha, and opaque ones keep an alpha of 1.
    frag_color = vec4(result.rgb * eye.w * result.a, result.a);
}
@end

@program mesh3d mesh3d_vs mesh3d_fs
