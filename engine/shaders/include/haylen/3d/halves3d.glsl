// The rounding of numbers to half floats, for the programs of 3D that keep a number in two half floats of an image: the nearest one and what it misses. A program pastes it into its fragment stage with `@include_block haylen_halves3d`.
@block haylen_halves3d
// The half floats nearest to two numbers, from their bits. Some drivers of Vulkan and OpenGL take `unpackHalf2x16(packHalf2x16(values))` for the values themselves, so what the half floats miss would come out as 0. The target rounds a number closer to 0 than 2^-14 once more, by at most 2^-25.
vec2 haylen_nearest_halves(vec2 values) {
    return uintBitsToFloat((floatBitsToUint(values) + 0x1000u) & 0xffffe000u);
}
@end
