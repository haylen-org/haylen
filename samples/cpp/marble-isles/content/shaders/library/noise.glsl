// Soft noise from -1 to 1 for the patches of the ground, the clouds and the gusts.
@block isles_noise
float noise_hash(vec2 cell) {
    vec2 turned = fract(cell * vec2(0.1031, 0.1137));
    turned += dot(turned, turned.yx + 33.33);
    return fract((turned.x + turned.y) * turned.x);
}

float isles_noise(vec2 point) {
    vec2 cell = floor(point);
    vec2 inner = fract(point);
    vec2 blend = inner * inner * (3.0 - 2.0 * inner);
    float low = mix(noise_hash(cell), noise_hash(cell + vec2(1.0, 0.0)), blend.x);
    float high = mix(noise_hash(cell + vec2(0.0, 1.0)), noise_hash(cell + vec2(1.0, 1.0)), blend.x);
    return mix(low, high, blend.y) * 2.0 - 1.0;
}
@end
