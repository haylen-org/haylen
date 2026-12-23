// The colors that the debug views of 3D show numbers and steps with, which a program pastes in with `@include_block haylen_palette3d`, as linear light.
@block haylen_palette3d
// A color of the wheel of hues at full saturation: red at 0, green at 1/3 and blue at 2/3.
vec3 haylen_palette_hue(float turn) {
    return clamp(abs(fract(vec3(turn) + vec3(0.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
}

// The color of a step counted from 0, such as a level of detail: red, orange, green, cyan, blue and violet, and white from the sixth on.
vec3 haylen_palette_step(int index) {
    if (index > 5) {
        return vec3(1.0);
    }
    return haylen_palette_hue(index == 1 ? 0.09 : index < 1 ? 0.0 : float(index) / 6.0);
}

// The color of a share from 0 to 1, from dark blue over teal and yellow to red.
vec3 haylen_palette_ramp(float share) {
    float place = clamp(share, 0.0, 1.0) * 3.0;
    vec3 low = mix(vec3(0.02, 0.05, 0.25), vec3(0.0, 0.6, 0.55), clamp(place, 0.0, 1.0));
    vec3 middle = mix(low, vec3(0.95, 0.85, 0.2), clamp(place - 1.0, 0.0, 1.0));
    return mix(middle, vec3(0.9, 0.1, 0.1), clamp(place - 2.0, 0.0, 1.0));
}
@end
