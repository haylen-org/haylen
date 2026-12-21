// The standard surface of 3D, the surface shader of every material without a shader of its own, on the surface contract of `haylen/surface3d.glsl`: its base color times its base color texture and the colors of the vertices, and for a lit surface the metallic and roughness model of glTF with its textures, its emission and its transmission. Besides the features of the contract, the renderer compiles it with `HAYLEN_MAPS` for a lit surface with texture coordinates that reads the metallic and roughness, normal, occlusion and emissive textures of its material, while `HAYLEN_UV` means a base color texture, and with `HAYLEN_EXTENSIONS` for a lit surface whose material has layers, which reads their values, the maps of its map texture and the flakes of its base.
@feature maps HAYLEN_MAPS HAYLEN_UV
@include haylen/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
// The material of the surface: the base color in linear light, the settings, of which the second number is 1 when the base color texture holds sRGB values that the sampler does not decode, the surface: the metallic share, the roughness, the scale of the normal texture and the strength of the occlusion texture, and the emission in linear light times its strength, with 1 in its last number when the emissive texture holds sRGB values that the sampler does not decode, the transmission: its share, the index of refraction, the thickness in meters and 1 over the attenuation distance, the attenuation color in linear light with the refraction of the volume, `kHaylenRefractionThin`, `kHaylenRefractionSphere` or `kHaylenRefractionPlanar`, and the volume: the dispersion, the distance from the camera where the fade starts, 1 over the signed length of the fade and 1 when the surface fades with the distance. Then two rows for each texture of the material, the base color, the metallic and roughness, the normal, the occlusion and the emissive texture: the rows of the turn of the texture coordinates of the texture, with the set of texture coordinates in the fourth number of the second row.
layout(binding=6) uniform mesh3d_material {
    vec4 base_color;
    vec4 material_settings;
    vec4 surface;
    vec4 emission;
    vec4 transmission;
    vec4 attenuation;
    vec4 volume;
    vec4 texture_rows[10];
};

const int kTextureBaseColor = 0;
const int kTextureMetallicRoughness = 1;
const int kTextureNormal = 2;
const int kTextureOcclusion = 3;
const int kTextureEmissive = 4;

// The texture coordinates that a texture or a map reads through the two rows of its transform, the second set when the lowest bit of the fourth number of the second row is set.
vec2 transform_coordinates(vec4 first, vec4 second, HaylenFragment f) {
    vec2 uv = f.uv;
#ifdef HAYLEN_UV1
    uv = mod(second.w, 2.0) > 0.5 ? f.uv1 : f.uv;
#endif
    return vec2(dot(first.xyz, vec3(uv, 1.0)), dot(second.xyz, vec3(uv, 1.0)));
}

vec2 texture_coordinates(int texture_index, HaylenFragment f) {
    return transform_coordinates(texture_rows[texture_index * 2], texture_rows[texture_index * 2 + 1], f);
}

#ifdef HAYLEN_EXTENSIONS
// The layers of the material: the clear coat with its roughness and the scale of its normal map, the sheen color in linear light with its roughness, the specular color in linear light with the strength of the specular layer, the thin film with its index of refraction and the thinnest and thickest film in nanometers, the stretch of the highlight with the cosine and the sine of the turn of its direction, the color of the diffuse light that passes from behind in linear light with its share, the flakes with their share of the base, the cells of the flakes for each unit of the texture coordinates, the tilt of their normals and their roughness, the color of the flakes in linear light, the color of the subsurface in linear light with its share, and the radius of the subsurface in meters for each color with the anisotropy of its scattering. Then two rows for each map of the material, in the order of `Material3D::Map` of the engine: the rows of the turn of the texture coordinates of the map, with the layer of the map texture in the fourth number of the first row, or -1 for no map, and in the fourth number of the second row the set of texture coordinates plus 2 times the wrap across plus 8 times the wrap down, 0 to clamp, 1 to repeat and 2 to mirror.
layout(binding=7) uniform mesh3d_extensions {
    vec4 layer_clearcoat;
    vec4 layer_sheen;
    vec4 layer_specular;
    vec4 layer_iridescence;
    vec4 layer_anisotropy;
    vec4 layer_diffuse_transmission;
    vec4 layer_flakes;
    vec4 layer_flake_color;
    vec4 layer_subsurface;
    vec4 layer_subsurface_radius;
    vec4 map_rows[28];
};

const int kLayerClearcoat = 0;
const int kLayerClearcoatRoughness = 1;
const int kLayerClearcoatNormal = 2;
const int kLayerSheenColor = 3;
const int kLayerSheenRoughness = 4;
const int kLayerSpecular = 5;
const int kLayerSpecularColor = 6;
const int kLayerIridescence = 7;
const int kLayerIridescenceThickness = 8;
const int kLayerAnisotropy = 9;
const int kLayerDiffuseTransmission = 10;
const int kLayerDiffuseTransmissionColor = 11;
const int kLayerSubsurface = 12;
const int kLayerSubsurfaceColor = 13;

// The maps of the material, one layer each of one texture array of the material, whose sampler repeats, so each map wraps itself by its own wrap.
layout(binding=9) uniform texture2DArray map_texture;
layout(binding=7) uniform sampler map_sampler;
#endif

#ifdef HAYLEN_UV
layout(binding=0) uniform texture2D base_color_texture;
layout(binding=0) uniform sampler base_color_sampler;
#endif
#ifdef HAYLEN_MAPS
// The metallic share in the blue channel and the roughness in the green one, the normal in the space of the tangents, the occlusion in the red channel and the emission, each of which the renderer replaces with a white texture that changes nothing when the material has none.
layout(binding=1) uniform texture2D metallic_roughness_texture;
layout(binding=1) uniform sampler metallic_roughness_sampler;
layout(binding=2) uniform texture2D normal_texture;
layout(binding=2) uniform sampler normal_sampler;
layout(binding=3) uniform texture2D occlusion_texture;
layout(binding=3) uniform sampler occlusion_sampler;
layout(binding=4) uniform texture2D emissive_texture;
layout(binding=4) uniform sampler emissive_sampler;
#endif

#ifdef HAYLEN_MAPS
// The normal of the normal texture in the world. The tangents of the surface run along the texture coordinates that the texture reads, so a turned or mirrored texture turns its normals back into them, keeping their tilt.
vec3 read_normal(HaylenFragment f) {
    vec4 first = texture_rows[kTextureNormal * 2];
    vec4 second = texture_rows[kTextureNormal * 2 + 1];
    vec3 tangent_normal = texture(sampler2D(normal_texture, normal_sampler), transform_coordinates(first, second, f)).rgb * 2.0 - 1.0;
    vec2 tilt = tangent_normal.xy * surface.z;
    vec2 turned = mat2(first.xy, second.xy) * tilt;
    float turned_length = length(turned);
    if (turned_length > 0.0) {
        tilt = turned * (length(tilt) / turned_length);
    }

    HaylenFragment frame = f;
#ifdef HAYLEN_UV1
    if (mod(second.w, 2.0) > 0.5) {
        frame.uv = f.uv1;
    }
#endif
    return haylen_map_normal(frame, vec3(tilt, tangent_normal.z));
}
#endif

#ifdef HAYLEN_EXTENSIONS
float wrap_map(float coordinate, float mode, float half_texel) {
    if (mode > 1.5) {
        float folded = mod(coordinate, 2.0);
        return folded > 1.0 ? 2.0 - folded : folded;
    }
    return mode > 0.5 ? coordinate : clamp(coordinate, half_texel, 1.0 - half_texel);
}

// A map of the material at the point, or the value given for a material without it. The slopes of its texture coordinates come before the wrap, so the seam of a repeated or mirrored map keeps its mip level.
vec4 read_map(int map, HaylenFragment f, vec4 missing) {
    vec4 first = map_rows[map * 2];
    vec4 second = map_rows[map * 2 + 1];
    if (first.w < 0.0) {
        return missing;
    }

    vec2 coordinates = transform_coordinates(first, second, f);
    vec2 across = dFdx(coordinates);
    vec2 down = dFdy(coordinates);
    vec2 half_texel = 0.5 / vec2(textureSize(sampler2DArray(map_texture, map_sampler), 0).xy);
    float wrap_across = mod(floor(second.w * 0.5), 4.0);
    float wrap_down = floor(second.w / 8.0);
    vec2 wrapped = vec2(wrap_map(coordinates.x, wrap_across, half_texel.x), wrap_map(coordinates.y, wrap_down, half_texel.y));
    return textureGrad(sampler2DArray(map_texture, map_sampler), vec3(wrapped, first.w), across, down);
}

uint layer_hash(uvec2 cell) {
    uint value = cell.x * 1664525u + cell.y * 1013904223u;
    value ^= value >> 16u;
    value *= 2246822519u;
    value ^= value >> 13u;
    value *= 3266489917u;
    return value ^ (value >> 16u);
}

// The flakes of the base, round flecks of metal in a grid of cells over the texture coordinates, each in a cell with a share of the cells, a place in its cell and a tilt of its own, as a metallic paint holds them, which spark one by one near the eye and blend into a metal of their share and of a roughness that their tilts widen once a cell grows smaller than a pixel.
void layer_add_flakes(HaylenFragment f, inout HaylenSurface s) {
    vec2 grid = f.uv * layer_flakes.y;
    float footprint = max(length(dFdx(grid)), length(dFdy(grid)));
    vec2 cell = floor(grid);
    uint hashed = layer_hash(uvec2(ivec2(cell) + 65536));
    vec4 random = vec4(uvec4(hashed, hashed >> 8u, hashed >> 16u, hashed >> 24u) & 255u) / 255.0;
    vec2 center = vec2(0.3) + random.zw * 0.4;
    float edge = length(grid - cell - center);
    float inside = random.x < layer_flakes.x ? clamp((0.3 - edge) / max(footprint, 1e-4) + 0.5, 0.0, 1.0) : 0.0;
    float sharp = clamp(2.0 - footprint, 0.0, 1.0);
    float average = layer_flakes.x * 0.28;
    float share = mix(average, inside, sharp);
    mat3 frame = haylen_tangent_frame(f, s.normal);
    uint turned = layer_hash(uvec2(hashed, 2654435769u));
    vec2 tilt = (vec2(uvec2(turned, turned >> 16u) & 65535u) / 65535.0 * 2.0 - 1.0) * layer_flakes.z;
    vec3 flake_normal = normalize(frame * vec3(tilt, 1.0));
    s.base_color = mix(s.base_color, layer_flake_color.rgb, share);
    s.metallic = mix(s.metallic, 1.0, share);
    s.roughness = mix(s.roughness, mix(sqrt(layer_flakes.w * layer_flakes.w + layer_flakes.z), layer_flakes.w, sharp), share);
    s.normal = normalize(mix(s.normal, flake_normal, share * sharp));
}
#endif

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    vec4 result = base_color;
#ifdef HAYLEN_UV
    vec4 texel = texture(sampler2D(base_color_texture, base_color_sampler), texture_coordinates(kTextureBaseColor, f));
    if (material_settings.y > 0.5) {
        texel.rgb = haylen_decode_srgb(texel.rgb);
    }
    result *= texel;
#endif
#ifdef HAYLEN_COLOR
    result *= f.color;
#endif
    s.base_color = result.rgb;
    s.alpha = result.a;
    if (volume.w > 0.5) {
        s.alpha *= 1.0 - clamp((distance(haylen_draw_eye, f.world_position) - volume.y) * volume.z, 0.0, 1.0);
    }
    s.metallic = surface.x;
    s.roughness = surface.y;
    s.emission = emission.rgb;
    s.transmission = transmission.x;
    s.ior = transmission.y;
    s.thickness = transmission.z;
    s.attenuation = transmission.w;
    s.attenuation_color = attenuation.rgb;
    s.refraction = int(attenuation.w + 0.5);
    s.dispersion = volume.x;
#ifdef HAYLEN_MAPS
    vec4 metallic_roughness = texture(sampler2D(metallic_roughness_texture, metallic_roughness_sampler), texture_coordinates(kTextureMetallicRoughness, f));
    s.metallic *= metallic_roughness.b;
    s.roughness *= metallic_roughness.g;
    s.normal = read_normal(f);
    s.occlusion = 1.0 + surface.w * (texture(sampler2D(occlusion_texture, occlusion_sampler), texture_coordinates(kTextureOcclusion, f)).r - 1.0);
    vec3 glow = texture(sampler2D(emissive_texture, emissive_sampler), texture_coordinates(kTextureEmissive, f)).rgb;
    if (emission.w > 0.5) {
        glow = haylen_decode_srgb(glow);
    }
    s.emission *= glow;
#endif
#ifdef HAYLEN_EXTENSIONS
    // The values of each layer, times the channel of its map that glTF names, or the red of the subsurface and the colors of its color, with the colors of the maps decoded from sRGB.
    s.clearcoat = layer_clearcoat.x * read_map(kLayerClearcoat, f, vec4(1.0)).r;
    s.clearcoat_roughness = layer_clearcoat.y * read_map(kLayerClearcoatRoughness, f, vec4(1.0)).g;
    s.clearcoat_normal = f.face_normal;
    if (map_rows[kLayerClearcoatNormal * 2].w >= 0.0) {
        vec3 coat_normal = read_map(kLayerClearcoatNormal, f, vec4(0.5, 0.5, 1.0, 1.0)).rgb * 2.0 - 1.0;
        s.clearcoat_normal = haylen_map_normal(f, vec3(coat_normal.xy * layer_clearcoat.z, coat_normal.z));
    }
    s.sheen_color = layer_sheen.rgb * haylen_decode_srgb(read_map(kLayerSheenColor, f, vec4(1.0)).rgb);
    s.sheen_roughness = layer_sheen.w * read_map(kLayerSheenRoughness, f, vec4(1.0)).a;
    s.specular = layer_specular.w * read_map(kLayerSpecular, f, vec4(1.0)).a;
    s.specular_color = layer_specular.rgb * haylen_decode_srgb(read_map(kLayerSpecularColor, f, vec4(1.0)).rgb);
    s.iridescence = layer_iridescence.x * read_map(kLayerIridescence, f, vec4(1.0)).r;
    s.iridescence_ior = layer_iridescence.y;
    s.iridescence_thickness = mix(layer_iridescence.z, layer_iridescence.w, read_map(kLayerIridescenceThickness, f, vec4(1.0)).g);
    vec3 stretch = read_map(kLayerAnisotropy, f, vec4(1.0, 0.5, 1.0, 1.0)).rgb;
    vec2 along = stretch.rg * 2.0 - 1.0;
    along = vec2(layer_anisotropy.y * along.x - layer_anisotropy.z * along.y, layer_anisotropy.z * along.x + layer_anisotropy.y * along.y);
    s.anisotropy = layer_anisotropy.x * stretch.b;
    s.anisotropy_direction = haylen_tangent_frame(f, f.face_normal) * vec3(along, 0.0);
    s.diffuse_transmission = layer_diffuse_transmission.w * read_map(kLayerDiffuseTransmission, f, vec4(1.0)).a;
    s.diffuse_transmission_color = layer_diffuse_transmission.rgb * haylen_decode_srgb(read_map(kLayerDiffuseTransmissionColor, f, vec4(1.0)).rgb);
    s.subsurface = layer_subsurface.w * read_map(kLayerSubsurface, f, vec4(1.0)).r;
    s.subsurface_color = layer_subsurface.rgb * haylen_decode_srgb(read_map(kLayerSubsurfaceColor, f, vec4(1.0)).rgb);
    s.subsurface_radius = layer_subsurface_radius.xyz;
    s.subsurface_anisotropy = layer_subsurface_radius.w;
    if (layer_flakes.x > 0.0) {
        layer_add_flakes(f, s);
    }
#endif
}
@end

// Unlit surfaces take a texture, vertex colors and a mask, and lit ones also their normals, the textures of their materials, shadows with the soft filters of their lights and the light of the screen, each with and without the layers of their materials, whose maps read texture coordinates through the variants with `uv` or `maps`. Transmissive surfaces read the shadows, the light of the screen and every texture of their material whatever they hold, so they pick only their normals, tangents, textures and vertex colors, the G-buffer takes the normals, the alpha of a mask and the motion, the revealage of weighted transparency the texture and the vertex colors that its alpha reads, the shadow maps the alpha of a mask with the moments of the variance filters, the transmittance map of the shadows the texture and the vertex colors that the color and the alpha of a transparent surface read, and the mask of outlines what the G-buffer takes but the motion. The blended surfaces of a view whose camera clears only its depth draw with the variants of `additive`, which take what the other view variants take but a mask. Each view variant compiles with and without logarithmic depth, and every variant with and without a skin and morph targets.
@variants surface3d [uv] [color] [mask] [logdepth] [skin] [morph]
@variants surface3d (lit) [uv|maps|normal|normal uv|normal maps|normal tangent maps] [color] [mask] [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth] [skin] [morph]
@variants surface3d (lit) [maps|normal|normal maps|normal tangent maps] [color] (shadows) [pcss] [moments] (occlusion) (transmission) [logdepth] [skin] [morph]
@variants surface3d (lit) (extensions) [uv|maps|normal|normal uv|normal tangent uv|normal maps|normal tangent maps] [color] [mask] [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth] [skin] [morph]
@variants surface3d (lit) (extensions) [maps|normal|normal maps|normal tangent maps] [color] (shadows) [pcss] [moments] (occlusion) (transmission) [logdepth] [skin] [morph]
@variants surface3d (additive) [uv] [color] [logdepth] [skin] [morph]
@variants surface3d (additive) (lit) [uv|maps|normal|normal uv|normal maps|normal tangent maps] [color] [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth] [skin] [morph]
@variants surface3d (additive) (lit) [maps|normal|normal maps|normal tangent maps] [color] (shadows) [pcss] [moments] (occlusion) (transmission) [logdepth] [skin] [morph]
@variants surface3d (additive) (lit) (extensions) [uv|maps|normal|normal uv|normal tangent uv|normal maps|normal tangent maps] [color] [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth] [skin] [morph]
@variants surface3d (additive) (lit) (extensions) [maps|normal|normal maps|normal tangent maps] [color] (shadows) [pcss] [moments] (occlusion) (transmission) [logdepth] [skin] [morph]
@variants surface3d (gbuffer) [normal] [mask|uv mask|color mask|uv color mask] [motion] [logdepth] [skin] [morph]
@variants surface3d (reveal) [uv] [color] [logdepth] [skin] [morph]
@variants surface3d (caster) [mask|uv mask|color mask|uv color mask] [skin] [morph] [moments]
@variants surface3d (caster) (transmittance) [uv] [color] [skin] [morph]
@variants surface3d (outline) [normal] [mask|uv mask|color mask|uv color mask] [logdepth] [skin] [morph]
