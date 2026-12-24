// What the points of the lit surfaces of 3D reflect from a light, worked out from the values of the point alone, without a derivative, an image of the view or a light of the frame, so `haylen/3d/lighting3d.glsl` lights the views with it and the program `pathtrace3d` the paths that it follows.
// A stage that pastes `haylen_lobes3d` has the blocks `haylen_brdf3d` of `haylen/3d/brdf3d.glsl` and `haylen_shadings3d` before it, defines `HAYLEN_LAYERS` for the layers of a surface or `HAYLEN_SIMPLE` for the simple models, and holds the function `haylen_ltc_lookup(int layer, vec2 place)`, which reads the table of the reflection of GGX.
@block haylen_shadings3d
// The shading models of a lit surface, which `shading` of a surface takes in a variant with `extensions`: the metallic and roughness model of glTF, the flat bands of light and the hard highlight of a toon surface, the two shifted highlights of hair along the direction of the stretch of the surface, and a surface that shows only the shadows that fall on it, as its base color with an alpha that grows with the light they hold back. A variant with `HAYLEN_SIMPLE` takes the cheap models of Lambert, a matte surface, and of Blinn and Phong, with a highlight.
const int kHaylenShadingStandard = 0;
const int kHaylenShadingToon = 1;
const int kHaylenShadingHair = 2;
const int kHaylenShadingShadowOnly = 3;
const int kHaylenShadingLambert = 4;
const int kHaylenShadingBlinnPhong = 5;
@end

// How the light of a point or spot light fades, which reads nothing.
@block haylen_light_fade3d
// A point or spot light fades with the square of its distance, as glTF asks, and to 0 at its range, smoothly enough that no edge shows.
float haylen_fade_with_distance(float distance, float range) {
    float ratio = distance / range;
    float ratio2 = ratio * ratio;
    float window = clamp(1.0 - ratio2 * ratio2, 0.0, 1.0);
    return window * window / max(distance * distance, 0.0001);
}
@end

@block haylen_lobes3d
// A perfect mirror would reflect a light of no size as a point of endless brightness, so the highlight keeps the width of a roughness of about 0.045.
const float kHaylenMinAlpha = 0.002;

// The share of the light of a sky of one radiance around the surface that the reflection of GGX sends toward the eye, as a scale of the reflectance at normal incidence and a bias, from the integral over the hemisphere that the second layer of the table of the rectangle lights holds across the roughness and the angle of the view: the share that the reflection keeps and the share of it that Fresnel adds toward a grazing view.
vec2 haylen_reflect_sky(float n_dot_v, float roughness) {
    vec2 cell = vec2(roughness, sqrt(1.0 - clamp(n_dot_v, 0.0, 1.0))) * 63.0;
    vec2 shares = haylen_ltc_lookup(1, cell).xy;
    return vec2(shares.x - shares.y, shares.y);
}

// The share of the reflection of the sky that the occlusion of a point leaves, narrower than the share of its diffuse light, since a smooth surface reflects the sky from one direction.
float haylen_occlude_reflection(float n_dot_v, float roughness, float occlusion) {
    return clamp(pow(max(n_dot_v + occlusion, 0.0), exp2(-16.0 * roughness - 1.0)) - 1.0 + occlusion, 0.0, 1.0);
}

// The layers of a lit surface over its metallic and roughness model, which `HaylenSurface` of `haylen/3d/surface3d.glsl` gives, and which a surface without them leaves at values that change nothing: the strength and the color of the reflection of a dielectric at a head-on view, a clear coat with its roughness and normal, a sheen with its color and roughness, a thin film with its strength, index of refraction and thickness in nanometers, the stretch of the highlight from 0 to 1 along a direction of the surface in the world, which a surface with a stretch gives, the diffuse light that passes through the surface from behind with its color, the share of the transmission that scatters into diffuse light with its color and its anisotropy, which sends it back toward the light at -1 and through the surface at 1, and the subsurface scattering with its share, its color, which tints the base color, its radius in meters for each color, the anisotropy of its scattering, the curve of the surface in 1 over meters, which the light under it wraps around, the thickness in meters that the light behind it crosses at least, the shading model of the surface with the bands and the softness of the edges of a toon surface and how far the highlights of hair shift along its strands, and the share of the reflection of its base that goes back toward the light, which leaves the clear coat, the sheen and the light that passes through as they are.
struct HaylenLayers {
    float specular;
    vec3 specular_color;
    float clearcoat;
    float clearcoat_roughness;
    vec3 clearcoat_normal;
    vec3 sheen_color;
    float sheen_roughness;
    float iridescence;
    float iridescence_ior;
    float iridescence_thickness;
    float anisotropy;
    vec3 anisotropy_direction;
    float diffuse_transmission;
    vec3 diffuse_transmission_color;
    float transmission_scatter;
    vec3 transmission_scatter_color;
    float transmission_scatter_anisotropy;
    float subsurface;
    vec3 subsurface_color;
    vec3 subsurface_radius;
    float subsurface_anisotropy;
    float subsurface_curvature;
    float subsurface_thickness;
    int shading;
    float toon_bands;
    float toon_softness;
    float hair_shift;
    float retroreflection;
};

// What every light of a point reflects, worked out once for the point: the diffuse color and the reflectance at a head-on and a grazing view with the width of the highlight, the scale that the specular share of a light gives the highlights, the scale that gives the reflection back the light that it loses between the microfacets of a rough surface, the share of the light from every side that the reflection sends toward the eye, which leaves the light that scatters under it the rest, and with the layers the reflectance of the thin film, the frame and widths of a stretched highlight, the clear coat with the share of the light under it that it lets through, the sheen with the share of the light under it that it lets through, the diffuse light that passes from behind with its share in its color, and the light that scatters under the surface with its color, how far it wraps past the edge between light and shadow for each color, its radius, its anisotropy and the thickness that the light behind it crosses at least, and the shading model with the bands and the softness of a toon surface, the shift of the highlights of hair and the color of the hair that tints its second highlight, and the share of the retroreflection of the base. A simple surface keeps the sharpness of its highlight of Blinn and Phong, or -1 for a surface of Lambert, which shows none.
struct HaylenLobes {
    vec3 diffuse_color;
    vec3 f0;
    vec3 f90;
    float alpha;
    float highlight;
    vec3 energy;
    vec3 reflected_share;
#ifdef HAYLEN_SIMPLE
    float shininess;
#endif
#ifdef HAYLEN_LAYERS
    vec3 film;
    float iridescence;
    float anisotropy;
    vec3 along;
    vec3 across;
    float alpha_along;
    float alpha_across;
    float clearcoat;
    vec3 clearcoat_normal;
    float clearcoat_alpha;
    float clearcoat_cover;
    vec3 sheen_color;
    float sheen_roughness;
    float sheen_share;
    float sheen_cover;
    vec3 transmitted_color;
    vec3 scatter_color;
    vec3 scatter_wrap;
    vec3 scatter_radius;
    float scatter_anisotropy;
    float scatter_thickness;
    int shading;
    float toon_bands;
    float toon_softness;
    float hair_shift;
    vec3 hair_color;
    float retroreflection;
#endif
};

vec3 haylen_fresnel(HaylenLobes lobes, float v_dot_h) {
    vec3 fresnel = haylen_fresnel_schlick(lobes.f0, lobes.f90, v_dot_h);
#ifdef HAYLEN_LAYERS
    fresnel = mix(fresnel, lobes.film, lobes.iridescence);
#endif
    return fresnel;
}

#ifdef HAYLEN_LAYERS
// The turn of the colors of the space XYZ into the primaries of sRGB.
const mat3 kHaylenXyzToSrgb = mat3(3.2404542, -0.9692660, 0.0556434, -1.5371385, 1.8760108, -0.2040259, -0.4985314, 0.0415560, 1.0572252);

// The colors that the light of a path difference in nanometers takes through the sensitivity of the eye, with the shift of its phase for each color.
vec3 haylen_film_sensitivity(float difference, vec3 shift) {
    float phase = 2.0 * kHaylenPi * difference * 1e-9;
    vec3 value = vec3(5.4856e-13, 4.4201e-13, 5.2481e-13);
    vec3 position = vec3(1.6810e+06, 1.7953e+06, 2.2084e+06);
    vec3 spread = vec3(4.3278e+09, 9.3046e+09, 6.6121e+09);
    vec3 xyz = value * sqrt(2.0 * kHaylenPi * spread) * cos(position * phase + shift) * exp(-phase * phase * spread);
    xyz.x += 9.7470e-14 * sqrt(2.0 * kHaylenPi * 4.5282e+09) * cos(2.2399e+06 * phase + shift.x) * exp(-4.5282e+09 * phase * phase);
    return kHaylenXyzToSrgb * (xyz / 1.0685e-7);
}

float haylen_squared_reflectance(float inside, float outside) {
    float share = (inside - outside) / (inside + outside);
    return share * share;
}

// The reflectance of a thin film of the index of refraction and the thickness in nanometers over a surface of the reflectance at a head-on view, seen at the cosine of the view, through the interference of the light that the film reflects twice.
vec3 haylen_film_reflectance(float film_ior, float thickness, float cosine, vec3 f0) {
    float ior = mix(1.0, film_ior, smoothstep(0.0, 0.03, thickness));
    float sine2 = (1.0 - cosine * cosine) / (ior * ior);
    if (sine2 >= 1.0) {
        return vec3(1.0);
    }

    float inner_cosine = sqrt(1.0 - sine2);
    float r12 = haylen_squared_reflectance(ior, 1.0);
    float grazing = 1.0 - cosine;
    float first = r12 + (1.0 - r12) * grazing * grazing * grazing * grazing * grazing;
    float passed = 1.0 - first;
    float phase12 = ior < 1.0 ? kHaylenPi : 0.0;
    vec3 root = sqrt(clamp(f0, vec3(0.0), vec3(0.9999)));
    vec3 base_ior = (1.0 + root) / (1.0 - root);
    vec3 r1 = (base_ior - ior) / (base_ior + ior);
    r1 *= r1;
    float inner_grazing = 1.0 - inner_cosine;
    vec3 second = r1 + (1.0 - r1) * inner_grazing * inner_grazing * inner_grazing * inner_grazing * inner_grazing;
    vec3 phase23 = vec3(base_ior.x < ior ? kHaylenPi : 0.0, base_ior.y < ior ? kHaylenPi : 0.0, base_ior.z < ior ? kHaylenPi : 0.0);
    float difference = 2.0 * ior * thickness * inner_cosine;
    vec3 phase = vec3(kHaylenPi - phase12) + phase23;
    vec3 both = clamp(first * second, vec3(1e-5), vec3(0.9999));
    vec3 reflected = passed * passed * second / (1.0 - both);
    vec3 result = first + reflected;
    vec3 order = reflected - passed;
    for (int m = 1; m <= 2; ++m) {
        order *= sqrt(both);
        result += order * 2.0 * haylen_film_sensitivity(float(m) * difference, float(m) * phase);
    }
    return max(result, vec3(0.0));
}

// The sheen of cloth and dust, by a distribution of fibers that stand out of the surface, and the share of the light of a sky of one radiance that it sends toward the eye, the integral of that reflection over the hemisphere, which the second layer of the table of the rectangle lights holds across the roughness and the angle of the view.
float haylen_sheen_distribution(float n_dot_h, float roughness) {
    float inverse = 1.0 / max(roughness * roughness, 1e-3);
    float sine2 = max(1.0 - n_dot_h * n_dot_h, 0.0078125);
    return (2.0 + inverse) * pow(sine2, inverse * 0.5) / (2.0 * kHaylenPi);
}

float haylen_sheen_albedo(float n_dot_v, float roughness) {
    vec2 cell = vec2(roughness, sqrt(1.0 - clamp(n_dot_v, 0.0, 1.0))) * 63.0;
    return haylen_ltc_lookup(1, cell).w;
}

// The view that a retroreflective base reflects toward, the reflection of the view about the normal, which turns the reflection of a mirror into a reflection back toward the light at the same cosine of the view.
vec3 haylen_retro_view(vec3 n, vec3 v) {
    return 2.0 * n * dot(v, n) - v;
}

// The reflection of GGX stretched along a direction of the surface: the distribution and the visibility of Smith with a width along it and a width across it.
float haylen_stretched_reflection(HaylenLobes lobes, vec3 n, vec3 v, vec3 l, vec3 h, float n_dot_l, float n_dot_v) {
    float at = lobes.alpha_along;
    float ab = lobes.alpha_across;
    float a2 = at * ab;
    vec3 f = vec3(ab * dot(lobes.along, h), at * dot(lobes.across, h), a2 * max(dot(n, h), 0.0));
    float w2 = a2 / dot(f, f);
    float distribution = a2 * w2 * w2 / kHaylenPi;
    float view_term = n_dot_l * length(vec3(at * dot(lobes.along, v), ab * dot(lobes.across, v), n_dot_v));
    float light_term = n_dot_v * length(vec3(at * dot(lobes.along, l), ab * dot(lobes.across, l), n_dot_l));
    return distribution * clamp(0.5 / (view_term + light_term), 0.0, 1.0);
}
#endif

// The share of a pixel that the reflection of a smooth clear coat of an index of refraction of 1.5 reflects at a cosine.
float haylen_clearcoat_fresnel(float cosine) {
    float grazing = 1.0 - clamp(cosine, 0.0, 1.0);
    float grazing2 = grazing * grazing;
    return 0.04 + 0.96 * grazing2 * grazing2 * grazing;
}

// What the lights reflect from a point: the diffuse color that the metallic share and the transmission leave, the reflectance at a head-on view that the index of refraction gives a dielectric, 0.04 for the default of 1.5, tinted and scaled by the specular layer, and the base color of a metal, and with the layers the rest of the lobes at the cosine of the view.
HaylenLobes haylen_make_lobes(vec3 n, vec3 v, vec3 base, float metallic, float roughness, float transmission, float ior, HaylenLayers layers) {
    HaylenLobes lobes;
    lobes.highlight = 1.0;
    float reflectance = (ior - 1.0) / (ior + 1.0);
    vec3 dielectric = min(vec3(reflectance * reflectance) * layers.specular_color, vec3(1.0)) * layers.specular;
#ifdef HAYLEN_SIMPLE
    // A simple surface scatters all of its base color, a metal too, since it reflects no sky, and its highlight of Blinn and Phong takes the sharpness that the roughness gives the highlight of GGX.
    lobes.diffuse_color = base;
    lobes.f0 = mix(dielectric, base, metallic);
    lobes.f90 = lobes.f0;
    lobes.alpha = max(roughness * roughness, kHaylenMinAlpha);
    lobes.energy = vec3(1.0);
    lobes.reflected_share = vec3(0.0);
    lobes.shininess = layers.shading == kHaylenShadingBlinnPhong ? 2.0 / (lobes.alpha * lobes.alpha) - 2.0 : -1.0;
#else
    lobes.diffuse_color = base * (1.0 - metallic) * (1.0 - transmission);
    lobes.f0 = mix(dielectric, base, metallic);
    lobes.f90 = mix(vec3(layers.specular), vec3(1.0), metallic);
    lobes.alpha = max(roughness * roughness, kHaylenMinAlpha);

    // The reflection of GGX follows one bounce of the light, so a rough surface loses the light that bounces between its microfacets before it leaves. The reflection gives it back by the share that a white surface loses, tinted by the reflectance, as the multiple scattering of the microfacets does.
    float n_dot_v = max(dot(n, v), 1e-4);
    vec2 sky_share = haylen_reflect_sky(n_dot_v, roughness);
    lobes.energy = haylen_multiple_scattering(lobes.f0, sky_share);
    vec3 head_on = lobes.f0;
#ifdef HAYLEN_LAYERS
    lobes.iridescence = layers.iridescence;
    lobes.film = layers.iridescence > 0.0 ? haylen_film_reflectance(layers.iridescence_ior, layers.iridescence_thickness, n_dot_v, lobes.f0) : lobes.f0;
    head_on = mix(lobes.f0, lobes.film, lobes.iridescence);
    lobes.anisotropy = layers.anisotropy;
    lobes.along = normalize(layers.anisotropy_direction - n * dot(n, layers.anisotropy_direction) + n * 1e-6);
    lobes.across = cross(n, lobes.along);
    lobes.alpha_along = mix(lobes.alpha, 1.0, layers.anisotropy * layers.anisotropy);
    lobes.alpha_across = lobes.alpha;
    lobes.clearcoat = layers.clearcoat;
    lobes.clearcoat_normal = layers.clearcoat_normal;
    lobes.clearcoat_alpha = max(layers.clearcoat_roughness * layers.clearcoat_roughness, kHaylenMinAlpha);
    lobes.clearcoat_cover = 1.0 - layers.clearcoat * haylen_clearcoat_fresnel(dot(layers.clearcoat_normal, v));
    lobes.sheen_color = layers.sheen_color;
    lobes.sheen_roughness = max(layers.sheen_roughness, 0.07);

    // The light that the sheen takes leaves the layers under it the rest, and a surface without a sheen reads no share.
    float sheen_strength = max(max(layers.sheen_color.r, layers.sheen_color.g), layers.sheen_color.b);
    lobes.sheen_share = sheen_strength > 0.0 ? haylen_sheen_albedo(n_dot_v, lobes.sheen_roughness) : 0.0;
    lobes.sheen_cover = 1.0 - sheen_strength * lobes.sheen_share;

    // The diffuse transmission takes its share of the diffuse light to the back of the surface, and the scatter of the transmission splits its share of the light that passes into diffuse light toward the back and the front by its anisotropy.
    float scattered = transmission * layers.transmission_scatter * (1.0 - metallic);
    float through = (1.0 + layers.transmission_scatter_anisotropy) * 0.5;
    lobes.transmitted_color = layers.diffuse_transmission_color * (layers.diffuse_transmission * (1.0 - metallic) * (1.0 - transmission)) + layers.transmission_scatter_color * (scattered * through);

    // The subsurface takes its share of the diffuse light that stays on the front, and the light under it wraps past the edge between light and shadow by as much as its radius spans of the curve of the surface. What passes through the thickness leaves on the other side, so both sides together send out as much as arrives, half each for a surface without a thickness.
    lobes.scatter_radius = max(layers.subsurface_radius, vec3(1e-5));
    lobes.scatter_color = base * layers.subsurface_color * (layers.subsurface * (1.0 - layers.diffuse_transmission) * (1.0 - metallic) * (1.0 - transmission));
    lobes.scatter_color /= 1.0 + exp(-layers.subsurface_thickness / lobes.scatter_radius);
    lobes.diffuse_color *= (1.0 - layers.subsurface) * (1.0 - layers.diffuse_transmission);
    lobes.diffuse_color += layers.transmission_scatter_color * (scattered * (1.0 - through));
    lobes.scatter_wrap = clamp(layers.subsurface_radius * layers.subsurface_curvature, 0.0, 1.0);
    lobes.scatter_anisotropy = layers.subsurface_anisotropy;
    lobes.scatter_thickness = layers.subsurface_thickness;
    lobes.shading = layers.shading;
    lobes.toon_bands = max(layers.toon_bands, 1.0);
    lobes.toon_softness = clamp(layers.toon_softness, 0.0, 1.0);
    lobes.hair_shift = layers.hair_shift;
    lobes.hair_color = base;
    lobes.retroreflection = layers.retroreflection;
#endif

    // The reflection takes its share of the light of a lamp and of the sky alike by the angle of the view, so the light that scatters under it, toward the front or through from behind, never adds up with it to more than arrives.
    lobes.reflected_share = (head_on * sky_share.x + lobes.f90 * sky_share.y) * lobes.energy;
#endif
    return lobes;
}

// Widens the highlights by the size of the source of a light, half of the angle between its middle and its edge as the point sees it, since the half vector turns by half as much as the light does.
void haylen_widen_lobes(inout HaylenLobes lobes, float width) {
#ifndef HAYLEN_SIMPLE
    float width2 = width * width;
    lobes.alpha = min(sqrt(lobes.alpha * lobes.alpha + width2), 1.0);
#ifdef HAYLEN_LAYERS
    lobes.alpha_along = min(sqrt(lobes.alpha_along * lobes.alpha_along + width2), 1.0);
    lobes.alpha_across = min(sqrt(lobes.alpha_across * lobes.alpha_across + width2), 1.0);
    lobes.clearcoat_alpha = min(sqrt(lobes.clearcoat_alpha * lobes.clearcoat_alpha + width2), 1.0);
#endif
#endif
}

#ifdef HAYLEN_LAYERS
// The shade of a toon surface where the cosine between its normal and a light is `n_dot_l`: the cosine stepped into bands from dark at the edge of the light to its full light, each edge as soft as its softness, while one band is lit whole.
vec3 haylen_toon_steps(float n_dot_l, float bands, float softness) {
    if (bands < 1.5) {
        return vec3(1.0);
    }

    float level = n_dot_l * bands;
    float band = floor(level);
    float edge = clamp((level - band - 1.0) / max(softness, 1e-3) + 1.0, 0.0, 1.0);
    return vec3(min((band + edge) / (bands - 1.0), 1.0));
}

// The shade that a toon surface takes from each light, by the steps of its bands or by the ramp of a source that defines the hook, which `haylen/3d/surface3d.glsl` gives after the hooks of the source.
vec3 haylen_toon_ramp(float n_dot_l, float bands, float softness);

// The light that a toon surface sends toward the eye for each lux that reaches it along `l`: the diffuse light of Lambert in the shades of its ramp, and a highlight of GGX turned into a spot of half the brightness of its peak where the highlight passes half its peak, so the shape of the light stays while its shades turn flat. The diffuse light keeps what the reflection toward the half vector leaves and takes no `reflected_share`, which grows toward a grazing view and would shade the rim of the flat shades.
vec3 haylen_reflect_toon(HaylenLobes lobes, vec3 n, vec3 v, vec3 l) {
    float n_dot_l = dot(n, l);
    if (n_dot_l <= 0.0) {
        return vec3(0.0);
    }

    vec3 shade = haylen_toon_ramp(n_dot_l, lobes.toon_bands, lobes.toon_softness);
    vec3 h = normalize(l + v);
    float n_dot_v = max(dot(n, v), 0.0001);
    float peak = haylen_distribution_ggx(1.0, lobes.alpha);
    float shape = haylen_distribution_ggx(max(dot(n, h), 0.0), lobes.alpha) / peak;
    float spot = clamp((shape - 0.5) / max(lobes.toon_softness, 1e-3) + 0.5, 0.0, 1.0);
    vec3 fresnel = haylen_fresnel(lobes, max(dot(v, h), 0.0));
    vec3 highlight = fresnel * (spot * 0.5 * peak * haylen_visibility_smith(n_dot_l, n_dot_v, lobes.alpha) * n_dot_l * lobes.highlight);
    return (1.0 - fresnel) * lobes.diffuse_color * shade / kHaylenPi + highlight;
}

// How much a strand along `along` reflects toward the half vector `h`, the sine of the angle between them raised to the sharpness of the highlight and scaled so its energy stays as the sharpness changes.
float haylen_strand_highlight(vec3 along, vec3 h, float sharpness) {
    float along_h = dot(along, h);
    float sine = sqrt(max(1.0 - along_h * along_h, 1e-8));
    return (sharpness + 2.0) / (2.0 * kHaylenPi) * pow(sine, sharpness);
}

// The light that hair sends toward the eye for each lux that reaches it along `l`, with its strands along the direction of the stretch of the surface: a diffuse share that wraps around each strand, a white highlight that the strands shift toward their roots by the shift and a wider one tinted by the color of the hair that they shift toward their tips, each as sharp as the roughness allows. The diffuse light takes no `reflected_share`, which belongs to a flat surface and not to the round strands that reflect here.
vec3 haylen_reflect_hair(HaylenLobes lobes, vec3 n, vec3 v, vec3 l) {
    float n_dot_l = dot(n, l);
    float wrapped = clamp((n_dot_l + 0.5) / 2.25, 0.0, 1.0);
    vec3 result = lobes.diffuse_color * (wrapped / kHaylenPi);
    if (n_dot_l <= 0.0) {
        return result;
    }

    vec3 h = normalize(l + v);
    float sharpness = 2.0 / (lobes.alpha * lobes.alpha) - 2.0;
    float primary = haylen_strand_highlight(normalize(lobes.along + n * lobes.hair_shift), h, sharpness);
    float secondary = haylen_strand_highlight(normalize(lobes.along - n * lobes.hair_shift), h, sharpness * 0.25);
    vec3 fresnel = haylen_fresnel(lobes, max(dot(v, h), 0.0));
    return result + (fresnel * primary + fresnel * lobes.hair_color * secondary) * (n_dot_l * lobes.highlight);
}
#endif

// The light that the base of a point reflects from a light along `l` that lies above it toward `v`, its diffuse light and its reflection, under the layers over it.
vec3 haylen_reflect_base(HaylenLobes lobes, vec3 n, vec3 v, vec3 l, float n_dot_l) {
    vec3 h = normalize(l + v);
    float n_dot_v = max(dot(n, v), 0.0001);
    vec3 fresnel = haylen_fresnel(lobes, max(dot(v, h), 0.0));
    float specular = 0.0;
#ifdef HAYLEN_LAYERS
    if (lobes.anisotropy > 0.0) {
        specular = haylen_stretched_reflection(lobes, n, v, l, h, n_dot_l, n_dot_v);
    } else {
        specular = haylen_distribution_ggx(max(dot(n, h), 0.0), lobes.alpha) * haylen_visibility_smith(n_dot_l, n_dot_v, lobes.alpha);
    }
#else
    specular = haylen_distribution_ggx(max(dot(n, h), 0.0), lobes.alpha) * haylen_visibility_smith(n_dot_l, n_dot_v, lobes.alpha);
#endif
    vec3 diffuse = (1.0 - lobes.reflected_share) * lobes.diffuse_color / kHaylenPi;
    return (diffuse + fresnel * (specular * lobes.highlight * lobes.energy)) * n_dot_l;
}

// The light that the surface sends toward the eye for each lux that reaches it along `l`: the diffuse share of Lambert that the reflection leaves, and the specular reflection of GGX with the light it loses between its microfacets given back, with the layers stretched along a direction, under a sheen and a clear coat, with the diffuse light that passes from behind and the light under a scattering surface, which wraps past the edge between light and shadow and keeps its energy as it does.
vec3 haylen_reflect_light(HaylenLobes lobes, vec3 n, vec3 v, vec3 l) {
#ifdef HAYLEN_SIMPLE
    // The diffuse light of Lambert, and the highlight of Blinn and Phong scaled so its energy stays as its sharpness changes.
    float facing = max(dot(n, l), 0.0);
    vec3 reflected = lobes.diffuse_color / kHaylenPi;
    if (lobes.shininess >= 0.0) {
        float along = max(dot(n, normalize(l + v)), 1e-4);
        reflected += lobes.f0 * ((lobes.shininess + 8.0) / (8.0 * kHaylenPi) * pow(along, lobes.shininess) * lobes.highlight);
    }
    return reflected * facing;
#else
#ifdef HAYLEN_LAYERS
    if (lobes.shading == kHaylenShadingToon) {
        return haylen_reflect_toon(lobes, n, v, l);
    }
    if (lobes.shading == kHaylenShadingHair) {
        return haylen_reflect_hair(lobes, n, v, l);
    }
#endif
    float n_dot_l = dot(n, l);
    vec3 result = vec3(0.0);
    if (n_dot_l > 0.0) {
        result = haylen_reflect_base(lobes, n, v, l, n_dot_l);
#ifdef HAYLEN_LAYERS
        // A retroreflective base reflects as it would toward the reflection of the view about the normal, so its highlight sits where the light comes from.
        if (lobes.retroreflection > 0.0) {
            result = mix(result, haylen_reflect_base(lobes, n, haylen_retro_view(n, v), l, n_dot_l), lobes.retroreflection);
        }
#endif
    }
#ifdef HAYLEN_LAYERS
    vec3 h = normalize(l + v);
    float n_dot_v = max(dot(n, v), 0.0001);
    float v_dot_h = max(dot(v, h), 0.0);
    vec3 left = 1.0 - lobes.reflected_share;
    vec3 wrap = lobes.scatter_wrap;
    vec3 wrapped = clamp((n_dot_l + wrap) / ((1.0 + wrap) * (1.0 + wrap)), 0.0, 1.0);
    result += left * lobes.scatter_color * wrapped / kHaylenPi;
    if (n_dot_l < 0.0) {
        result += left * lobes.transmitted_color * (-n_dot_l / kHaylenPi);
    }
    if (n_dot_l > 0.0) {
        float sheen = haylen_sheen_distribution(max(dot(n, h), 0.0), lobes.sheen_roughness) / (4.0 * (n_dot_l + n_dot_v - n_dot_l * n_dot_v));
        result = result * lobes.sheen_cover + lobes.sheen_color * (sheen * n_dot_l);
    }
    float coat_n_dot_l = dot(lobes.clearcoat_normal, l);
    result *= lobes.clearcoat_cover;
    if (lobes.clearcoat > 0.0 && coat_n_dot_l > 0.0) {
        float coat_n_dot_v = max(dot(lobes.clearcoat_normal, v), 0.0001);
        float coat = haylen_distribution_ggx(max(dot(lobes.clearcoat_normal, h), 0.0), lobes.clearcoat_alpha) * haylen_visibility_smith(coat_n_dot_l, coat_n_dot_v, lobes.clearcoat_alpha);
        result += vec3(lobes.clearcoat * haylen_clearcoat_fresnel(v_dot_h) * coat * coat_n_dot_l * lobes.highlight);
    }
#endif
    return result;
#endif
}

#ifdef HAYLEN_LAYERS
// The light that reaches a scattering surface from behind along `l` and leaves toward the eye, over the thickness in meters that it crosses: each color fades over its radius, and the light turns toward the eye by the phase of Henyey and Greenstein of the anisotropy, scaled so that light that scatters every way keeps all of it, then leaves through the surface, whose reflection sends its share back inside, and passes the sheen and the clear coat.
vec3 haylen_scatter_through(HaylenLobes lobes, vec3 n, vec3 v, vec3 l, float thickness) {
    float behind = -dot(n, l);
    if (behind <= 0.0) {
        return vec3(0.0);
    }

    float g = lobes.scatter_anisotropy;
    float turn = 1.0 + g * g - 2.0 * g * dot(v, -l);
    float phase = (1.0 - g * g) / (turn * sqrt(turn));
    vec3 passed = exp(-thickness / lobes.scatter_radius);
    return (1.0 - lobes.reflected_share) * lobes.scatter_color * passed * (phase * behind * lobes.sheen_cover * lobes.clearcoat_cover / kHaylenPi);
}
#endif

@include_block haylen_light_fade3d
@end
