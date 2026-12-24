// The surfaces that the paths of `pathtrace3d.glsl` meet: the values of the standard material at the point of a triangle, read from the records that `graphics3d::TraceMaterials3D` writes, which hold the numbers of the standard surface of `mesh3d.glsl` in its order. A program that pastes `haylen_path_material3d` has the block `haylen_trace3d` and the blocks of the reflection before it.
@include haylen/3d/sampling3d.glsl

@block haylen_path_material3d
@include_block haylen_trace_directions
@include_block haylen_triplanar_places3d
// The texture coordinates of each vertex in one vector, and its tangent with the side of the bitangent and its color in the next.
layout(binding=4) readonly buffer haylen_path_details {
    uvec4 path_details[];
};

// The records of the materials, the places of the materials of each submesh, four to a vector, and the records of the lights.
layout(binding=5) readonly buffer haylen_path_records {
    uvec4 path_records[];
};

// Every texture and map that the materials read, each stretched over a layer, with its colors in sRGB as its files hold them.
layout(binding=1) uniform texture2DArray path_textures;
layout(binding=1) uniform sampler path_texture_sampler;

// The vectors of a material record: 20 of the standard surface, whose volume holds the start of a projection along the world in the place of its fade, 14 of its layers, two rows for each of its 29 maps, and then its kind and the layers of its other textures, whose places match those that `graphics3d::TraceMaterials3D` writes.
const uint kPathMaterialVectors = 94u;
const uint kPathTextureRows = 10u;
const uint kPathLayerValues = 20u;
const uint kPathMapRows = 34u;
const uint kPathKind = 92u;
const uint kPathTextureLayers = 93u;

// The flags of the kind of a material and of an instance.
const uint kPathUnlit = 1u;
const uint kPathDoubleSided = 2u;
const uint kPathFlat = 4u;
const uint kPathVolume = 8u;
const uint kPathFrontShadows = 16u;
const uint kPathBackShadows = 32u;
const uint kPathLeftOut = 64u;
const uint kPathCastsShadows = 1u;
const uint kPathReceivesShadows = 2u;
const uint kPathShadowOnly = 4u;

// The point of a triangle that a ray met: its place, its normal of the face toward the ray and the one between its vertices, its tangent, its texture coordinates and its color, its place and normal in the space of its mesh, the record of its material, and whether the ray came from its front.
struct PathPoint {
    vec3 position;
    vec3 face_normal;
    vec3 normal;
    vec4 tangent;
    vec4 coordinates;
    vec4 color;
    vec3 mesh_position;
    vec3 mesh_normal;
    vec3 along_u;
    vec3 along_v;
    float scale;
    uint material;
    uint instance;
    bool front;
};

struct PathSurface {
    HaylenLobes lobes;
    vec3 normal;
    vec3 base_color;
    vec3 emission;
    float straight;
    float roughness;
    float ior;
    float dispersion;
    bool volume;
    vec3 attenuation_color;
    float attenuation;
};

vec4 path_number(uint place) {
    return uintBitsToFloat(path_records[place]);
}

vec4 path_material(uint material, uint row) {
    return path_number(material + row);
}

const uint kPathNoDirection = 0x80008000u;

vec4 path_unpack_color(uint packed) {
    return vec4(float(packed & 255u), float((packed >> 8u) & 255u), float((packed >> 16u) & 255u), float(packed >> 24u)) / 255.0;
}

float path_wrap(float coordinate, float mode, float half_texel) {
    if (mode > 1.5) {
        float folded = mod(coordinate, 2.0);
        return folded > 1.0 ? 2.0 - folded : folded;
    }
    return mode > 0.5 ? fract(coordinate) : clamp(coordinate, half_texel, 1.0 - half_texel);
}

// The texel of a layer at texture coordinates through the two rows of a transform, whose second row holds the set of the coordinates and the wraps in its fourth number.
vec4 path_texel(vec4 first, vec4 second, float layer, vec4 coordinates, float stereo_layout) {
    vec2 pair = mod(second.w, 2.0) > 0.5 ? coordinates.zw : coordinates.xy;
    vec2 turned = vec2(dot(first.xyz, vec3(pair, 1.0)), dot(second.xyz, vec3(pair, 1.0)));
    turned = stereo_layout > 1.5 ? vec2(turned.x, turned.y * 0.5) : (stereo_layout > 0.5 ? vec2(turned.x * 0.5, turned.y) : turned);
    float half_texel = 0.5 / float(textureSize(sampler2DArray(path_textures, path_texture_sampler), 0).x);
    vec2 place = vec2(path_wrap(turned.x, mod(floor(second.w * 0.5), 4.0), half_texel), path_wrap(turned.y, floor(second.w / 8.0), half_texel));
    return textureLod(sampler2DArray(path_textures, path_texture_sampler), vec3(place, layer), 0.0);
}

// The texel of one of the five textures of the material, base color, metallic and roughness, normal, occlusion and emission in this order, or the value given for a material without it.
vec4 path_texture(PathPoint point, uint index, vec4 missing) {
    vec4 kind = path_material(point.material, kPathKind);
    float layer = index == 0u ? kind.y : path_material(point.material, kPathTextureLayers)[int(index) - 1];
    if (layer < -0.5) {
        return missing;
    }
    return path_texel(path_material(point.material, kPathTextureRows + index * 2u), path_material(point.material, kPathTextureRows + index * 2u + 1u), layer, point.coordinates, kind.z);
}

vec4 path_map(PathPoint point, uint map, vec4 missing) {
    vec4 first = path_material(point.material, kPathMapRows + map * 2u);
    if (first.w < -0.5) {
        return missing;
    }
    return path_texel(first, path_material(point.material, kPathMapRows + map * 2u + 1u), first.w, point.coordinates, 0.0);
}

// The first node of the tree of the mesh of an instance, the first place of its materials, its flags and its layers. A program whose rays leave a surface that is no instance of the scene defines `HAYLEN_PATH_SURFACE` and `path_surface`, these numbers of the instance `kPathSurface`.
#ifdef HAYLEN_PATH_SURFACE
const uint kPathSurface = 0xFFFFFFFFu;
uvec4 path_surface();
#endif

uvec4 path_instance(uint instance) {
#ifdef HAYLEN_PATH_SURFACE
    if (instance == kPathSurface) {
        return path_surface();
    }
#endif
    return haylen_trace_places[instance * 8u + 3u];
}

uint path_instance_flags(uint instance) {
    return path_instance(instance).z;
}

// The record of the material of the triangle, from the places of the materials of its instance.
uint path_find_material(uint instance, uint triangle) {
    uint entry = path_instance(instance).y + haylen_trace_corners[triangle].w;
    return path_records[entry >> 2u][int(entry & 3u)] * kPathMaterialVectors;
}

vec4 path_find_coordinates(HaylenTraceHit hit) {
    uvec4 corners = haylen_trace_corners[hit.triangle];
    vec3 weights = vec3(1.0 - hit.corners.x - hit.corners.y, hit.corners);
    return uintBitsToFloat(path_details[corners.x * 2u]) * weights.x + uintBitsToFloat(path_details[corners.y * 2u]) * weights.y + uintBitsToFloat(path_details[corners.z * 2u]) * weights.z;
}

vec4 path_find_color(HaylenTraceHit hit) {
    uvec4 corners = haylen_trace_corners[hit.triangle];
    vec4 first = path_unpack_color(path_details[corners.x * 2u + 1u].z);
    vec4 second = path_unpack_color(path_details[corners.y * 2u + 1u].z);
    vec4 third = path_unpack_color(path_details[corners.z * 2u + 1u].z);
    vec4 color = first * (1.0 - hit.corners.x - hit.corners.y) + second * hit.corners.x + third * hit.corners.y;
    return color * haylen_trace_row(hit.instance, 7u);
}

// The share of each color that a volume leaves of the light that crosses it, from its attenuation color and the distance crossed in units of its attenuation distance. The floor keeps a color of 0 defined over a distance of 0, where some devices give no number.
vec3 path_attenuate(vec3 color, float crossed) {
    return pow(max(color, vec3(1e-4)), vec3(crossed));
}

// Lays the textures of a point on a plane of a triplanar projection, picked by the random number at the weights that the raster blends the planes by: the texture coordinates of both sets, as `haylen_triplanar` gives them, and the directions that they grow along. A projection along the world counts from the place of its origin, in meters without its whole kilometers.
void path_project(inout PathPoint point, vec4 projection, vec3 start, float random) {
    bool in_world = projection.x < 1.5;
    vec3 place = (in_world ? point.position + start : point.mesh_position) * projection.y;
    vec3 facing = in_world ? (point.front ? point.normal : -point.normal) : point.mesh_normal;
    vec3 sides = haylen_triplanar_sides(facing);
    vec3 weights = pow(abs(facing), vec3(max(projection.z, 1.0)));
    float picked = random * (weights.x + weights.y + weights.z);
    int axis = picked < weights.x ? 0 : (picked < weights.x + weights.y ? 1 : 2);
    vec2 plane = haylen_triplanar_place(axis, place, sides);
    vec3 across = axis == 0 ? vec3(0.0, 0.0, -sides.x) : vec3(axis == 1 ? 1.0 : sides.z, 0.0, 0.0);
    vec3 down = axis == 1 ? vec3(0.0, 0.0, sides.y) : vec3(0.0, -1.0, 0.0);

    point.coordinates = vec4(plane, plane);
    point.tangent = vec4(0.0);
    point.along_u = in_world ? across : haylen_trace_turn(point.instance, 4u, vec4(across, 0.0));
    point.along_v = in_world ? down : haylen_trace_turn(point.instance, 4u, vec4(down, 0.0));
}

// The base color with the alpha of the material at the point, which the test of the alpha and the surface share.
vec4 path_base_color(PathPoint point) {
    vec4 texel = path_texture(point, 0u, vec4(1.0));
    vec4 color = path_material(point.material, 0u) * vec4(haylen_decode_srgb(texel.rgb), texel.a) * point.color;
    vec4 detail = path_map(point, 16u, vec4(-1.0));
    if (detail.a > -0.5) {
        color.rgb *= haylen_decode_srgb(detail.rgb) / haylen_decode_srgb(vec3(0.5));
    }
    return vec4(color.rgb, color.a * path_map(point, 14u, vec4(1.0)).r);
}

// The point of the hit, with the random number that picks the plane of a projection.
PathPoint path_find_point(HaylenTraceHit hit, vec3 origin, vec3 direction, float random) {
    PathPoint point;
    uvec4 corners = haylen_trace_corners[hit.triangle];
    uvec4 first = haylen_trace_points[corners.x];
    uvec4 second = haylen_trace_points[corners.y];
    uvec4 third = haylen_trace_points[corners.z];
    vec3 weights = vec3(1.0 - hit.corners.x - hit.corners.y, hit.corners);
    vec3 corner = uintBitsToFloat(first.xyz);
    vec3 across = uintBitsToFloat(second.xyz) - corner;
    vec3 along = uintBitsToFloat(third.xyz) - corner;
    point.instance = hit.instance;
    point.material = path_find_material(hit.instance, hit.triangle);
    point.mesh_position = corner + across * hit.corners.x + along * hit.corners.y;

    // The rows that turn the world into the space of the mesh are the columns that turn a normal of the mesh into the world.
    vec3 row0 = haylen_trace_row(hit.instance, 0u).xyz;
    vec3 row1 = haylen_trace_row(hit.instance, 1u).xyz;
    vec3 row2 = haylen_trace_row(hit.instance, 2u).xyz;
    vec3 face = cross(across, along);
    point.mesh_normal = normalize(face);
    if (first.w != kPathNoDirection && second.w != kPathNoDirection && third.w != kPathNoDirection && (path_records[point.material + kPathKind].x & kPathFlat) == 0u) {
        vec3 blended = haylen_trace_unpack_direction(first.w) * weights.x + haylen_trace_unpack_direction(second.w) * weights.y + haylen_trace_unpack_direction(third.w) * weights.z;
        point.mesh_normal = dot(blended, blended) > 1e-12 ? normalize(blended) : point.mesh_normal;
    }

    vec3 world_face = normalize(row0 * face.x + row1 * face.y + row2 * face.z);
    point.front = dot(world_face, direction) < 0.0;
    float side = point.front ? 1.0 : -1.0;
    point.face_normal = world_face * side;
    point.normal = normalize(row0 * point.mesh_normal.x + row1 * point.mesh_normal.y + row2 * point.mesh_normal.z) * side;
    point.position = haylen_trace_turn(hit.instance, 4u, vec4(point.mesh_position, 1.0));
    vec3 sides = vec3(length(haylen_trace_turn(hit.instance, 4u, vec4(1.0, 0.0, 0.0, 0.0))), length(haylen_trace_turn(hit.instance, 4u, vec4(0.0, 1.0, 0.0, 0.0))), length(haylen_trace_turn(hit.instance, 4u, vec4(0.0, 0.0, 1.0, 0.0))));
    point.scale = (sides.x + sides.y + sides.z) / 3.0;

    uvec4 detail0 = path_details[corners.x * 2u + 1u];
    uvec4 detail1 = path_details[corners.y * 2u + 1u];
    uvec4 detail2 = path_details[corners.z * 2u + 1u];
    point.tangent = vec4(0.0);
    if (detail0.x != kPathNoDirection && detail1.x != kPathNoDirection && detail2.x != kPathNoDirection) {
        vec3 tangent = haylen_trace_unpack_direction(detail0.x) * weights.x + haylen_trace_unpack_direction(detail1.x) * weights.y + haylen_trace_unpack_direction(detail2.x) * weights.z;
        float mirrored = dot(cross(row0, row1), row2) < 0.0 ? -1.0 : 1.0;
        point.tangent = vec4(haylen_trace_turn(hit.instance, 4u, vec4(tangent, 0.0)), uintBitsToFloat(detail0.y) * mirrored);
    }

    // The directions of the surface along which each texture coordinate of the first set grows, which a mesh without tangents turns its normal textures by.
    vec4 uv0 = uintBitsToFloat(path_details[corners.x * 2u]);
    vec4 uv1 = uintBitsToFloat(path_details[corners.y * 2u]) - uv0;
    vec4 uv2 = uintBitsToFloat(path_details[corners.z * 2u]) - uv0;
    vec3 world_across = haylen_trace_turn(hit.instance, 4u, vec4(across, 0.0));
    vec3 world_along = haylen_trace_turn(hit.instance, 4u, vec4(along, 0.0));
    float turn = uv1.x * uv2.y - uv2.x * uv1.y < 0.0 ? -1.0 : 1.0;
    point.along_u = (world_across * uv2.y - world_along * uv1.y) * turn;
    point.along_v = (world_along * uv1.x - world_across * uv2.x) * turn;
    point.coordinates = uv0 + uv1 * hit.corners.x + uv2 * hit.corners.y;
    point.color = path_find_color(hit);
    vec4 projection = path_material(point.material, 7u);
    if (projection.x > 0.5) {
        path_project(point, projection, path_material(point.material, 6u).yzw, random);
    }
    return point;
}

// The directions along the texture coordinates around a normal, across and up as the normal textures of glTF take them.
mat3 path_frame(PathPoint point, vec3 normal) {
    if (dot(point.tangent.xyz, point.tangent.xyz) > 1e-12) {
        vec3 tangent = point.tangent.xyz - normal * dot(normal, point.tangent.xyz);
        if (dot(tangent, tangent) > 1e-12) {
            tangent = normalize(tangent);
            return mat3(tangent, cross(normal, tangent) * (point.front ? point.tangent.w : -point.tangent.w), normal);
        }
    }

    vec3 across = point.along_u - normal * dot(normal, point.along_u);
    if (dot(across, across) < 1e-20) {
        across = cross(abs(normal.y) < 0.999 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0), normal);
    }
    across = normalize(across);
    vec3 up = cross(normal, across);
    return mat3(across, dot(up, point.along_v) > 0.0 ? -up : up, normal);
}

// The normal of a texel of a normal texture, turned back from the transform of its coordinates into those of the frame with its tilt scaled, whose y runs against the second coordinate.
vec3 path_untilt(vec4 first, vec4 second, vec3 texel, float scale) {
    vec3 tilted = texel * 2.0 - 1.0;
    vec2 tilt = tilted.xy * scale;
    vec2 turned = mat2(first.x, -first.y, -second.x, second.y) * tilt;
    float turned_length = length(turned);
    return vec3(turned_length > 0.0 ? turned * (length(tilt) / turned_length) : tilt, tilted.z);
}

// A direction along the surface that a map holds, across and up its coordinates, turned back in the same way, up to its length and its sign.
vec2 path_untilt_direction(vec4 first, vec4 second, vec2 along) {
    return mat2(second.y, second.x, first.y, first.x) * along;
}

// A normal of a normal texture around a normal of the surface, whose back shows the relief of its front from behind, as `haylen_side_normal` turns it.
vec3 path_map_normal(PathPoint point, vec3 around, vec3 tilted) {
    vec3 normal = path_frame(point, around) * (point.front ? tilted : vec3(-tilted.xy, tilted.z));
    return dot(normal, normal) > 1e-12 ? normalize(normal) : around;
}

vec3 path_find_normal(PathPoint point, vec3 view) {
    vec3 normal = point.normal;
    vec4 texel = path_texture(point, 2u, vec4(-1.0));
    if (texel.a > -0.5) {
        float scale = path_material(point.material, 2u).z;
        if (path_material(point.material, kPathLayerValues + 11u).z > 0.5) {
            vec3 tilted = texel.rgb * 2.0 - 1.0;
            vec3 turned = haylen_trace_row(point.instance, 0u).xyz * tilted.x + haylen_trace_row(point.instance, 1u).xyz * tilted.y + haylen_trace_row(point.instance, 2u).xyz * tilted.z;
            normal = normalize(turned) * (point.front ? 1.0 : -1.0);
        } else {
            normal = path_map_normal(point, normal, path_untilt(path_material(point.material, kPathTextureRows + 4u), path_material(point.material, kPathTextureRows + 5u), texel.rgb, scale));
        }
    }

    vec4 detail = path_map(point, 17u, vec4(-1.0));
    if (detail.a > -0.5) {
        normal = path_map_normal(point, normal, path_untilt(path_material(point.material, kPathMapRows + 34u), path_material(point.material, kPathMapRows + 35u), detail.rgb, path_material(point.material, kPathLayerValues + 10u).y));
    }

    // A normal that faces away from the view, which a texture or the blend between vertices tilts there, turns back to its edge, since no light leaves the surface below it.
    float facing = dot(normal, view);
    return facing < 0.001 ? normalize(normal + view * (0.001 - facing)) : normal;
}

// What the material shows at the point: its lobes for the light that it reflects and scatters, the light that it sends out itself, and the share of the light that it lets through straight, with the volume behind it.
PathSurface path_find_surface(PathPoint point, vec3 view) {
    PathSurface surface;
    uint material = point.material;
    vec4 values = path_material(material, 2u);
    vec4 passes = path_material(material, 4u);
    vec4 volume = path_material(material, 5u);
    vec4 metallic_roughness = path_texture(point, 1u, vec4(1.0));
    vec3 base = path_base_color(point).rgb;
    float metallic = values.x * metallic_roughness.b;
    surface.roughness = values.y * metallic_roughness.g;
    surface.normal = path_find_normal(point, view);
    surface.emission = path_material(material, 3u).rgb * haylen_decode_srgb(path_texture(point, 4u, vec4(1.0)).rgb);

    vec4 coat = path_material(material, kPathLayerValues);
    vec4 sheen = path_material(material, kPathLayerValues + 1u);
    vec4 specular = path_material(material, kPathLayerValues + 2u);
    vec4 film = path_material(material, kPathLayerValues + 3u);
    vec4 stretch = path_material(material, kPathLayerValues + 4u);
    vec4 diffuse_transmission = path_material(material, kPathLayerValues + 5u);
    vec4 subsurface = path_material(material, kPathLayerValues + 8u);
    vec4 scatter = path_material(material, kPathLayerValues + 13u);

    HaylenLayers layers;
    layers.specular = specular.w * path_map(point, 5u, vec4(1.0)).a;
    layers.specular_color = specular.rgb * haylen_decode_srgb(path_map(point, 6u, vec4(1.0)).rgb);
    layers.clearcoat = coat.x * path_map(point, 0u, vec4(1.0)).r;
    layers.clearcoat_roughness = coat.y * path_map(point, 1u, vec4(1.0)).g;
    layers.clearcoat_normal = point.normal;
    vec4 coat_normal = path_map(point, 2u, vec4(-1.0));
    if (coat_normal.a > -0.5) {
        layers.clearcoat_normal = path_map_normal(point, point.normal, path_untilt(path_material(material, kPathMapRows + 4u), path_material(material, kPathMapRows + 5u), coat_normal.rgb, coat.z));
    }
    layers.sheen_color = sheen.rgb * haylen_decode_srgb(path_map(point, 3u, vec4(1.0)).rgb);
    layers.sheen_roughness = sheen.w * path_map(point, 4u, vec4(1.0)).a;
    layers.iridescence = film.x * path_map(point, 7u, vec4(1.0)).r;
    layers.iridescence_ior = film.y;
    layers.iridescence_thickness = mix(film.z, film.w, path_map(point, 8u, vec4(1.0)).g);
    vec3 stretched = path_map(point, 9u, vec4(1.0, 0.5, 1.0, 1.0)).rgb;
    vec2 along = stretched.rg * 2.0 - 1.0;
    vec4 stretch_first = path_material(material, kPathMapRows + 18u);
    if (stretch_first.w > -0.5) {
        along = path_untilt_direction(stretch_first, path_material(material, kPathMapRows + 19u), along);
    }
    along = vec2(stretch.y * along.x - stretch.z * along.y, stretch.z * along.x + stretch.y * along.y);
    layers.anisotropy = stretch.x * stretched.b;
    layers.anisotropy_direction = path_frame(point, point.normal) * vec3(along, 0.0);
    layers.diffuse_transmission = diffuse_transmission.w * path_map(point, 10u, vec4(1.0)).a;
    layers.diffuse_transmission_color = diffuse_transmission.rgb * haylen_decode_srgb(path_map(point, 11u, vec4(1.0)).rgb);
    layers.transmission_scatter = scatter.w * path_map(point, 25u, vec4(1.0)).a;
    layers.transmission_scatter_color = scatter.rgb * haylen_decode_srgb(path_map(point, 26u, vec4(1.0)).rgb);
    layers.transmission_scatter_anisotropy = path_material(material, kPathLayerValues + 12u).w;

    // The light under a scattering surface leaves where it came in, as diffuse light of its color.
    float under = subsurface.w * path_map(point, 12u, vec4(1.0)).r;
    base *= mix(vec3(1.0), subsurface.rgb * haylen_decode_srgb(path_map(point, 13u, vec4(1.0)).rgb), under * (1.0 - metallic));
    layers.subsurface = 0.0;
    layers.subsurface_color = vec3(1.0);
    layers.subsurface_radius = vec3(0.0);
    layers.subsurface_anisotropy = 0.0;
    layers.subsurface_curvature = 0.0;
    layers.subsurface_thickness = 0.0;
    layers.shading = kHaylenShadingStandard;
    layers.toon_bands = 1.0;
    layers.toon_softness = 0.0;
    layers.hair_shift = 0.0;
    layers.retroreflection = coat.w * path_map(point, 21u, vec4(1.0)).r;

    float transmission = passes.x * path_map(point, 19u, vec4(1.0)).r;
    surface.base_color = base;
    surface.ior = passes.y;
    surface.lobes = haylen_make_lobes(surface.normal, view, base, metallic, surface.roughness, transmission, passes.y, layers);
    surface.straight = transmission * (1.0 - layers.transmission_scatter) * (1.0 - metallic);
    surface.volume = (path_records[material + kPathKind].x & kPathVolume) != 0u;
    surface.attenuation_color = volume.rgb;
    surface.attenuation = passes.w;
    surface.dispersion = path_material(material, 6u).x;
    return surface;
}

mat3 path_axes(vec3 normal) {
    vec3 across = normalize(cross(abs(normal.y) < 0.999 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0), normal));
    return mat3(across, cross(normal, across), normal);
}
@end
