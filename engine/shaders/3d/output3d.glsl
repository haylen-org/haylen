// Draws the color image of a 3D view into its area of the destination of the frame, taking its linear light through the grading and the tone mapping of its camera into the sRGB that the destinations of the frame hold. The renderer compiles it with `HAYLEN_AGX`, `HAYLEN_ACES`, `HAYLEN_REINHARD`, `HAYLEN_CINEON` or `HAYLEN_NEUTRAL` for the curve of the camera, and without them for a view that clips its light at 1, each also with `HAYLEN_LUT` for a camera whose grading ends in a color table and with `HAYLEN_AUTO_EXPOSURE` for a camera whose exposure adapts, whose stops the one texel of the exposure image of the view holds.
@include ../screen.glsl
@include haylen/tone3d.glsl

@fs output3d_fs
// The settings: 1 in the first number when the rows of the image run from the bottom, as on OpenGL, the lines that the view covers in the second, 0 for all of them, 1 for columns and 2 for rows, the parity of those lines in the third, and 1 in the fourth when the camera grades its colors. The area is the rectangle that the view covers, in pixels of the destination from its top-left corner. The grading takes the light through the rows of its matrix of white balance, hue and saturation, then its contrast, in the fourth number of the first row, around middle gray, and after the curve takes the colors through the brightness, in the fourth number of the second row, the lift, the inverse of the gamma and the gain. The fourth number of the third row is the white point of the curve of Reinhard, and the look of AgX is its slope, its power and, in the fourth number of the slope, its saturation, with 1 in the fourth number of the power for a look other than the base. The fourth number of `lut` is 1 for a view of 8 bits, whose image holds its light compressed.
layout(binding=0) uniform output3d_params {
    vec4 settings;
    vec4 area;
    vec4 grade_red;
    vec4 grade_green;
    vec4 grade_blue;
    vec4 lift;
    vec4 inverse_gamma;
    vec4 gain;
    vec4 look_slope;
    vec4 look_power;
    vec4 lut;
};
layout(binding=0) uniform texture2D view_texture;
layout(binding=0) uniform sampler view_sampler;
#ifdef HAYLEN_AUTO_EXPOSURE
layout(binding=2) uniform texture2D exposure_texture;
layout(binding=2) uniform sampler exposure_sampler;
#endif
#ifdef HAYLEN_LUT
// The color table reads each color at the center of its steps, the scale and the offset of the first two numbers of `lut`, and mixes the graded color in by the strength in its third.
layout(binding=1) uniform texture3D lut_texture;
layout(binding=1) uniform sampler lut_sampler;
#endif

in vec2 uv;
out vec4 frag_color;

// Only values past the linear segment take the curve, which are positive, so the power takes a base that cannot be negative.
vec3 encode_srgb(vec3 linear) {
    vec3 low = linear * 12.92;
    vec3 high = 1.055 * pow(max(linear, vec3(0.0)), vec3(1.0 / 2.4)) - 0.055;
    return mix(high, low, vec3(lessThanEqual(linear, vec3(0.0031308))));
}

@include_block haylen_tone3d

// The image holds light premultiplied by its alpha, which takes its curve and its encoding without its alpha and is premultiplied again. A view of half floats keeps the colors of textures of Display P3 that sRGB cannot show, which come into its gamut with their hue kept before the grading and the curve. An eye of a stereo view that covers alternate columns or rows of the display leaves the lines of the other eye, which the coordinates of the area give in the turn of the display.
void main() {
    if (settings.y > 0.5) {
        vec2 pixel = floor(area.xy + uv * area.zw);
        float line = settings.y > 1.5 ? pixel.y : pixel.x;
        if (mod(line, 2.0) != settings.z) {
            discard;
        }
    }

    vec2 point = settings.x > 0.5 ? vec2(uv.x, 1.0 - uv.y) : uv;
    vec4 light = texture(sampler2D(view_texture, view_sampler), point);
    vec3 straight = light.a > 0.0 ? light.rgb / light.a : vec3(0.0);
    if (lut.w > 0.5) {
        straight = haylen_expand_light(straight);
    }
#ifdef HAYLEN_AUTO_EXPOSURE
    straight *= exp2(texture(sampler2D(exposure_texture, exposure_sampler), vec2(0.5)).r);
#endif
    straight = haylen_fit_gamut(straight, vec3(0.2126, 0.7152, 0.0722));
    bool graded = settings.w > 0.5;
    if (graded) {
        straight = haylen_grade_light(straight, grade_red, grade_green, grade_blue);
    }

#if defined(HAYLEN_AGX)
    straight = haylen_agx(straight, look_slope, look_power);
#elif defined(HAYLEN_ACES)
    straight = haylen_aces(straight);
#elif defined(HAYLEN_REINHARD)
    straight = haylen_reinhard(straight, grade_blue.a);
#elif defined(HAYLEN_CINEON)
    straight = haylen_cineon(straight);
#elif defined(HAYLEN_NEUTRAL)
    straight = haylen_neutral(straight);
#else
    straight = min(straight, vec3(1.0));
#endif

    // The grading of the screen works on the encoded colors, where the lift, the gamma and the gain act on what a person sees as darks, middle tones and lights.
    vec3 encoded = encode_srgb(straight);
    if (graded) {
        encoded *= grade_green.a;
        encoded = pow(max(encoded * gain.rgb + lift.rgb * (1.0 - encoded), vec3(0.0)), inverse_gamma.rgb);
        encoded = clamp(encoded, 0.0, 1.0);
#ifdef HAYLEN_LUT
        vec3 table = texture(sampler3D(lut_texture, lut_sampler), encoded * lut.x + lut.y).rgb;
        encoded = clamp(mix(encoded, table, lut.z), 0.0, 1.0);
#endif
    }

    frag_color = vec4(encoded * light.a, light.a);
}
@end

@program output3d screen_vs output3d_fs
