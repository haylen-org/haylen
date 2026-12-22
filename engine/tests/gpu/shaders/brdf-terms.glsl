// The programs of the GPU tests that write the terms of the reflection of `haylen/3d/brdf3d.glsl` into a float render target of 64 pixels in a row, so the tests compare each term with the formula it follows. The column of a pixel picks the parameters: the cosine is its column modulo 8 plus 1, over 8, and the roughness its column over 8 plus 2, over 9.
@include haylen/3d/brdf3d.glsl

@vs terms_vs
void main() {
    vec2 corner = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
}
@end

@block terms_parameters
@include_block haylen_brdf3d

float terms_cosine() {
    return (mod(floor(gl_FragCoord.x), 8.0) + 1.0) / 8.0;
}

float terms_roughness() {
    return (floor(floor(gl_FragCoord.x) / 8.0) + 2.0) / 9.0;
}
@end

// The distribution of GGX at the cosine as the cosine between the normal and the half vector, the visibility of Smith with the cosine of the light and half of it as the cosine of the view, the reflectance of Schlick of a dielectric of 0.04 at the cosine, and the diffuse light of Burley with the cosine of the light, half of it as the cosine of the view and the cosine as the cosine between the light and the half vector.
@fs terms_fs
@include_block terms_parameters

layout(location=0) out vec4 frag_color;

void main() {
    float cosine = terms_cosine();
    float roughness = terms_roughness();
    float alpha = roughness * roughness;
    float distribution = haylen_distribution_ggx(cosine, alpha);
    float visibility = haylen_visibility_smith(cosine, 0.5 * cosine, alpha);
    float fresnel = haylen_fresnel_schlick(vec3(0.04), vec3(1.0), cosine).r;
    float burley = haylen_diffuse_burley(cosine, 0.5 * cosine, cosine, roughness);
    frag_color = vec4(distribution, visibility, fresnel, burley);
}
@end

// The diffuse light of Lambert and the scale of multiple scattering of the reflectances 0.04, 0.5 and 1 with the cosine as the scale and a tenth of the roughness as the bias of the reflection of the sky.
@fs scattering_fs
@include_block terms_parameters

layout(location=0) out vec4 frag_color;

void main() {
    vec3 scattering = haylen_multiple_scattering(vec3(0.04, 0.5, 1.0), vec2(terms_cosine(), 0.1 * terms_roughness()));
    frag_color = vec4(haylen_diffuse_lambert(), scattering);
}
@end

@program terms terms_vs terms_fs
@program scattering terms_vs scattering_fs
