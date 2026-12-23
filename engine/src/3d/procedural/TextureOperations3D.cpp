#include "3d/procedural/TextureOperations3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "3d/procedural/TextureNoise3D.hpp"
#include "3d/procedural/TexturePatterns3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::procedural3d {

template <std::size_t Count, typename Function> constexpr TextureOperations3D::Kernel TextureOperations3D::perLane(Function /*function*/) noexcept {
    return &runLanes<Count, Function>;
}

template <std::size_t Count, typename Function> void TextureOperations3D::runLanes(std::span<const Argument> inputs, std::span<Texel> result, std::size_t lanes) noexcept {
    for (std::size_t texel = 0; texel < result.size(); ++texel) {
        Texel& made = result[texel];
        for (std::size_t lane = 0; lane < lanes; ++lane) {
            // clang-format off
            made[lane] = [&]<std::size_t... Input>(std::index_sequence<Input...>) {
                return Function{}(inputs[Input].at(texel)[lane]...);
            }(std::make_index_sequence<Count>{});
            // clang-format on
        }

        if (lanes == 1) {
            made = fill(made[0]);
        }
    }
}

template <typename Function> constexpr TextureOperations3D::Kernel TextureOperations3D::perTexel(Function /*function*/) noexcept {
    return &runTexels<Function>;
}

template <typename Function> void TextureOperations3D::runTexels(std::span<const Argument> inputs, std::span<Texel> result, std::size_t lanes) noexcept {
    for (std::size_t texel = 0; texel < result.size(); ++texel) {
        const Texel made = Function{}(Texels(inputs, texel));
        result[texel] = lanes == 1 ? fill(made[0]) : made;
    }
}

// The operations with their inputs. An input without a value of its own takes 0.
struct TextureOperations3D::Table {
    static constexpr Texel kZero{};
    static constexpr Texel kOne{1.0F, 1.0F, 1.0F, 1.0F};
    static constexpr Texel kHalf{0.5F, 0.5F, 0.5F, 0.5F};
    static constexpr Texel kTwo{2.0F, 2.0F, 2.0F, 2.0F};
    static constexpr Texel kBlack{0.0F, 0.0F, 0.0F, 1.0F};

    static constexpr std::array kIn{Input{"in"}};
    static constexpr std::array kInOfOnes{Input{"in", Kind::Same, kOne}};
    static constexpr std::array kInOfBlack{Input{"in", Kind::Four, kBlack}};
    static constexpr std::array kInOfAny{Input{"in", Kind::Any}};
    static constexpr std::array kValue{Input{"value"}};
    static constexpr std::array kDot{Input{"in"}, Input{"note", Kind::Text}};
    static constexpr std::array kSum{Input{"in1"}, Input{"in2"}};
    static constexpr std::array kProduct{Input{"in1"}, Input{"in2", Kind::Same, kOne}};
    static constexpr std::array kPairOfAny{Input{"in1", Kind::Any}, Input{"in2", Kind::Any}};
    static constexpr std::array kPairOfThree{Input{"in1", Kind::Three}, Input{"in2", Kind::Three}};
    static constexpr std::array kInvert{Input{"in"}, Input{"amount", Kind::Same, kOne}};
    static constexpr std::array kAtan2{Input{"iny", Kind::Same, kOne}, Input{"inx"}};
    static constexpr std::array kClamp{Input{"in"}, Input{"low"}, Input{"high", Kind::Same, kOne}};
    static constexpr std::array kRemap{Input{"in"}, Input{"inlow"}, Input{"inhigh", Kind::Same, kOne}, Input{"outlow"}, Input{"outhigh", Kind::Same, kOne}};
    static constexpr std::array kRange{Input{"in"}, Input{"inlow"}, Input{"inhigh", Kind::Same, kOne}, Input{"gamma", Kind::Same, kOne}, Input{"outlow"}, Input{"outhigh", Kind::Same, kOne}, Input{"doclamp", Kind::One}};
    static constexpr std::array kContrast{Input{"in"}, Input{"amount", Kind::Same, kOne}, Input{"pivot", Kind::Same, kHalf}};
    static constexpr std::array kLuminance{Input{"in"}, Input{"lumacoeffs", Kind::Three, kLightWeights}};
    static constexpr std::array kSaturate{Input{"in"}, Input{"amount", Kind::One, kOne}, Input{"lumacoeffs", Kind::Three, kLightWeights}};
    static constexpr std::array kHsvAdjust{Input{"in"}, Input{"amount", Kind::Three, Texel{0.0F, 1.0F, 1.0F, 0.0F}}};
    static constexpr std::array kColorCorrect{Input{"in", Kind::Same, kOne}, Input{"hue", Kind::One}, Input{"saturation", Kind::One, kOne}, Input{"gamma", Kind::One, kOne}, Input{"lift", Kind::One}, Input{"gain", Kind::One, kOne}, Input{"contrast", Kind::One, kOne}, Input{"contrastpivot", Kind::One, kHalf}, Input{"exposure", Kind::One}};
    static constexpr std::array kBlend{Input{"fg"}, Input{"bg"}, Input{"mix", Kind::One, kOne}};
    static constexpr std::array kMix{Input{"fg"}, Input{"bg"}, Input{"mix"}};
    static constexpr std::array kInside{Input{"in"}, Input{"mask", Kind::One, kOne}};
    static constexpr std::array kOutside{Input{"in"}, Input{"mask", Kind::One}};
    static constexpr std::array kIfGreater{Input{"value1", Kind::One, kOne}, Input{"value2", Kind::One}, Input{"in1"}, Input{"in2"}};
    static constexpr std::array kIfEqual{Input{"value1", Kind::One}, Input{"value2", Kind::One}, Input{"in1"}, Input{"in2"}};
    static constexpr std::array kSwitch{Input{"which", Kind::One}, Input{"in1"}, Input{"in2"}, Input{"in3"}, Input{"in4"}, Input{"in5"}, Input{"in6"}, Input{"in7"}, Input{"in8"}, Input{"in9"}, Input{"in10"}};
    static constexpr std::array kCombine{Input{"in1", Kind::One}, Input{"in2", Kind::One}, Input{"in3", Kind::One}, Input{"in4", Kind::One}};
    static constexpr std::array kExtract{Input{"in", Kind::Any}, Input{"index", Kind::One}};
    static constexpr std::array kRotate2D{Input{"in", Kind::Two}, Input{"amount", Kind::One}};
    static constexpr std::array kRotate3D{Input{"in", Kind::Three}, Input{"amount", Kind::One}, Input{"axis", Kind::Three, Texel{0.0F, 1.0F, 0.0F, 0.0F}}};
    static constexpr std::array kPlace{Input{"texcoord", Kind::Two}, Input{"pivot", Kind::Two}, Input{"scale", Kind::Two, kOne}, Input{"rotate", Kind::One}, Input{"offset", Kind::Two}, Input{"operationorder", Kind::One}};
    static constexpr std::array kReflect{Input{"in", Kind::Three, Texel{1.0F, 0.0F, 0.0F, 0.0F}}, Input{"normal", Kind::Normal}};
    static constexpr std::array kRefract{Input{"in", Kind::Three, Texel{1.0F, 0.0F, 0.0F, 0.0F}}, Input{"normal", Kind::Normal}, Input{"ior", Kind::One, kOne}};

    static constexpr std::array kTexCoord{Input{"index", Kind::One}};
    static constexpr std::array kImage{Input{"texcoord", Kind::Coordinates}, Input{"file", Kind::File}, Input{"default"}, Input{"uaddressmode", Kind::Text}, Input{"vaddressmode", Kind::Text}, Input{"filtertype", Kind::Text}, Input{"layer", Kind::Text}, Input{"framerange", Kind::Text}, Input{"frameoffset", Kind::One}, Input{"frameendaction", Kind::Text}};
    static constexpr std::array kTiledImage{Input{"texcoord", Kind::Coordinates}, Input{"file", Kind::File}, Input{"default"}, Input{"uvtiling", Kind::Two, kOne}, Input{"uvoffset", Kind::Two}, Input{"realworldimagesize", Kind::Two, kOne}, Input{"realworldtilesize", Kind::Two, kOne}, Input{"filtertype", Kind::Text}, Input{"framerange", Kind::Text}, Input{"frameoffset", Kind::One}, Input{"frameendaction", Kind::Text}};

    static constexpr std::array kRampAcross{Input{"valuel"}, Input{"valuer"}, Input{"texcoord", Kind::Coordinates}};
    static constexpr std::array kRampDown{Input{"valuet"}, Input{"valueb"}, Input{"texcoord", Kind::Coordinates}};
    static constexpr std::array kRampOfFour{Input{"valuetl"}, Input{"valuetr"}, Input{"valuebl"}, Input{"valuebr"}, Input{"texcoord", Kind::Coordinates}};
    static constexpr std::array kSplitAcross{Input{"valuel"}, Input{"valuer"}, Input{"texcoord", Kind::Coordinates}, Input{"center", Kind::One, kHalf}};
    static constexpr std::array kSplitDown{Input{"valuet"}, Input{"valueb"}, Input{"texcoord", Kind::Coordinates}, Input{"center", Kind::One, kHalf}};
    static constexpr std::array kRamp{Input{"texcoord", Kind::Coordinates}, Input{"type", Kind::One}, Input{"interpolation", Kind::One, kOne}, Input{"num_intervals", Kind::One, kTwo}, Input{"interval1", Kind::One}, Input{"color1", Kind::Four, kBlack}, Input{"interval2", Kind::One, kOne}, Input{"color2", Kind::Four, kOne}, Input{"interval3", Kind::One, kOne}, Input{"color3", Kind::Four, kOne}, Input{"interval4", Kind::One, kOne}, Input{"color4", Kind::Four, kOne}, Input{"interval5", Kind::One, kOne}, Input{"color5", Kind::Four, kOne}, Input{"interval6", Kind::One, kOne}, Input{"color6", Kind::Four, kOne}, Input{"interval7", Kind::One, kOne}, Input{"color7", Kind::Four, kOne}, Input{"interval8", Kind::One, kOne}, Input{"color8", Kind::Four, kOne}, Input{"interval9", Kind::One, kOne}, Input{"color9", Kind::Four, kOne}, Input{"interval10", Kind::One, kOne}, Input{"color10", Kind::Four, kOne}};
    static constexpr std::array kRampPart{Input{"x", Kind::One}, Input{"interval1", Kind::One}, Input{"interval2", Kind::One, kOne}, Input{"color1", Kind::Four, kBlack}, Input{"color2", Kind::Four, kOne}, Input{"interpolation", Kind::One, kOne}, Input{"prev_color", Kind::Four, kBlack}, Input{"interval_num", Kind::One, kOne}, Input{"num_intervals", Kind::One, kTwo}};

    static constexpr std::array kNoise2D{Input{"texcoord", Kind::Coordinates}, Input{"amplitude", Kind::Same, kOne}, Input{"pivot", Kind::One}};
    static constexpr std::array kNoise3D{Input{"position", Kind::Position}, Input{"amplitude", Kind::Same, kOne}, Input{"pivot", Kind::One}};
    static constexpr Texel kThree{3.0F, 3.0F, 3.0F, 3.0F};
    static constexpr std::array kFractal2D{Input{"texcoord", Kind::Coordinates}, Input{"amplitude", Kind::Same, kOne}, Input{"octaves", Kind::Octaves, kThree}, Input{"lacunarity", Kind::One, kTwo}, Input{"diminish", Kind::One, kHalf}};
    static constexpr std::array kFractal3D{Input{"position", Kind::Position}, Input{"amplitude", Kind::Same, kOne}, Input{"octaves", Kind::Octaves, kThree}, Input{"lacunarity", Kind::One, kTwo}, Input{"diminish", Kind::One, kHalf}};
    static constexpr std::array kCells2D{Input{"texcoord", Kind::Coordinates}};
    static constexpr std::array kCells3D{Input{"position", Kind::Position}};
    static constexpr std::array kScatter2D{Input{"texcoord", Kind::Coordinates}, Input{"jitter", Kind::One, kOne}, Input{"style", Kind::One}};
    static constexpr std::array kScatter3D{Input{"position", Kind::Position}, Input{"jitter", Kind::One, kOne}, Input{"style", Kind::One}};
    static constexpr std::array kUnified2D{Input{"texcoord", Kind::Coordinates}, Input{"freq", Kind::Two, kOne}, Input{"offset", Kind::Two}, Input{"jitter", Kind::One, kOne}, Input{"outmin", Kind::One}, Input{"outmax", Kind::One, kOne}, Input{"clampoutput", Kind::One, kOne}, Input{"octaves", Kind::Octaves, kThree}, Input{"lacunarity", Kind::One, kTwo}, Input{"diminish", Kind::One, kHalf}, Input{"type", Kind::One}, Input{"style", Kind::One}};
    static constexpr std::array kUnified3D{Input{"position", Kind::Position}, Input{"freq", Kind::Three, kOne}, Input{"offset", Kind::Three}, Input{"jitter", Kind::One, kOne}, Input{"outmin", Kind::One}, Input{"outmax", Kind::One, kOne}, Input{"clampoutput", Kind::One, kOne}, Input{"octaves", Kind::Octaves, kThree}, Input{"lacunarity", Kind::One, kTwo}, Input{"diminish", Kind::One, kHalf}, Input{"type", Kind::One}, Input{"style", Kind::One}};
    static constexpr std::array kRandomFloat{Input{"in", Kind::One}, Input{"min", Kind::One}, Input{"max", Kind::One, kOne}, Input{"seed", Kind::One}};
    static constexpr std::array kRandomColor{Input{"in", Kind::One}, Input{"huelow", Kind::One}, Input{"huehigh", Kind::One, kOne}, Input{"saturationlow", Kind::One, Texel{0.825F, 0.825F, 0.825F, 0.825F}}, Input{"saturationhigh", Kind::One, kOne}, Input{"brightnesslow", Kind::One, kOne}, Input{"brightnesshigh", Kind::One, kOne}, Input{"seed", Kind::One}};

    static constexpr Texel kEight{8.0F, 8.0F, 8.0F, 8.0F};
    static constexpr Texel kThin{0.05F, 0.05F, 0.05F, 0.05F};
    static constexpr std::array kCheckers{Input{"texcoord", Kind::Coordinates}, Input{"uvtiling", Kind::Two, kEight}, Input{"uvoffset", Kind::Two}, Input{"color1", Kind::Three, kOne}, Input{"color2", Kind::Three}};
    static constexpr std::array kGrid{Input{"texcoord", Kind::Coordinates}, Input{"uvtiling", Kind::Two, kOne}, Input{"uvoffset", Kind::Two}, Input{"staggered", Kind::One}, Input{"thickness", Kind::One, kThin}};
    static constexpr std::array kTiledShape{Input{"texcoord", Kind::Coordinates}, Input{"uvtiling", Kind::Two, kOne}, Input{"uvoffset", Kind::Two}, Input{"staggered", Kind::One}, Input{"size", Kind::One, kHalf}};
    static constexpr std::array kShape{Input{"texcoord", Kind::Coordinates}, Input{"center", Kind::Two}, Input{"radius", Kind::One, kHalf}};
    static constexpr std::array kLine{Input{"texcoord", Kind::Coordinates}, Input{"center", Kind::Two}, Input{"radius", Kind::One, Texel{0.1F, 0.1F, 0.1F, 0.1F}}, Input{"point1", Kind::Two, Texel{0.25F, 0.25F, 0.25F, 0.25F}}, Input{"point2", Kind::Two, Texel{0.75F, 0.75F, 0.75F, 0.75F}}};

    // The work of one point of each noise.
    static constexpr std::uint32_t kPlaneWork = 40;
    static constexpr std::uint32_t kVolumeWork = 90;

    // clang-format off
    static constexpr std::array kOperations{
        Operation{"constant", kValue, nullptr, 0, 0, Role::Value},
        Operation{"dot", kDot, nullptr, 0, 0, Role::Value},
        Operation{"separate2", kInOfAny, nullptr, 0, 0, Role::Separate},
        Operation{"separate3", kInOfAny, nullptr, 0, 0, Role::Separate},
        Operation{"separate4", kInOfAny, nullptr, 0, 0, Role::Separate},
        Operation{"texcoord", kTexCoord, nullptr, 0, 0, Role::Coordinates},
        Operation{"image", kImage, nullptr, 12, 0, Role::Image},
        Operation{"tiledimage", kTiledImage, perTexel([](const Texels& in) noexcept { const math::Vec2 place = (in.vector(0) * in.vector(3) - in.vector(4)) / in.vector(5) * in.vector(6); return Texel{place.x, place.y}; }), 16, 0, Role::Image},

        Operation{"add", kSum, perLane<2>([](float a, float b) noexcept { return a + b; })},
        Operation{"subtract", kSum, perLane<2>([](float a, float b) noexcept { return a - b; })},
        Operation{"multiply", kProduct, perLane<2>([](float a, float b) noexcept { return a * b; })},
        Operation{"divide", kProduct, perLane<2>([](float a, float b) noexcept { return a / b; }), 2},
        Operation{"modulo", kProduct, perLane<2>([](float a, float b) noexcept { return TexturePatterns3D::modulo(a, b); }), 3},
        Operation{"fract", kIn, perLane<1>([](float a) noexcept { return a - std::floor(a); })},
        Operation{"invert", kInvert, perLane<2>([](float a, float amount) noexcept { return amount - a; })},
        Operation{"absval", kIn, perLane<1>([](float a) noexcept { return std::abs(a); })},
        Operation{"floor", kIn, perLane<1>([](float a) noexcept { return std::floor(a); })},
        Operation{"ceil", kIn, perLane<1>([](float a) noexcept { return std::ceil(a); })},
        Operation{"round", kIn, perLane<1>([](float a) noexcept { return std::round(a); })},
        Operation{"power", kProduct, perLane<2>([](float a, float b) noexcept { return std::pow(a, b); }), 20},
        Operation{"safepower", kProduct, perLane<2>([](float a, float b) noexcept { return sign(a) * std::pow(std::abs(a), b); }), 20},
        Operation{"sin", kIn, perLane<1>([](float a) noexcept { return std::sin(a); }), 10},
        Operation{"cos", kIn, perLane<1>([](float a) noexcept { return std::cos(a); }), 10},
        Operation{"tan", kIn, perLane<1>([](float a) noexcept { return std::tan(a); }), 15},
        Operation{"asin", kIn, perLane<1>([](float a) noexcept { return std::asin(a); }), 15},
        Operation{"acos", kIn, perLane<1>([](float a) noexcept { return std::acos(a); }), 15},
        Operation{"atan2", kAtan2, perLane<2>([](float y, float x) noexcept { return std::atan2(y, x); }), 20},
        Operation{"sqrt", kIn, perLane<1>([](float a) noexcept { return std::sqrt(a); }), 2},
        Operation{"ln", kInOfOnes, perLane<1>([](float a) noexcept { return std::log(a); }), 15},
        Operation{"exp", kIn, perLane<1>([](float a) noexcept { return std::exp(a); }), 15},
        Operation{"sign", kIn, perLane<1>([](float a) noexcept { return sign(a); })},
        Operation{"clamp", kClamp, perLane<3>([](float a, float low, float high) noexcept { return clamp(a, low, high); }), 2},
        Operation{"min", kSum, perLane<2>([](float a, float b) noexcept { return std::min(a, b); })},
        Operation{"max", kSum, perLane<2>([](float a, float b) noexcept { return std::max(a, b); })},
        Operation{"trianglewave", kIn, perLane<1>([](float a) noexcept { return 0.5F - std::abs(TexturePatterns3D::modulo(std::abs(a), 1.0F) - 0.5F); }), 3},
        Operation{"remap", kRemap, perLane<5>([](float a, float inLow, float inHigh, float outLow, float outHigh) noexcept { return remap(a, inLow, inHigh, outLow, outHigh); }), 4},
        Operation{"range", kRange, perLane<7>([](float a, float inLow, float inHigh, float gamma, float outLow, float outHigh, float clamps) noexcept { return range(a, inLow, inHigh, gamma, outLow, outHigh, clamps != 0.0F); }), 30},
        Operation{"smoothstep", kClamp, perLane<3>([](float a, float low, float high) noexcept { return TexturePatterns3D::smoothstep(a, low, high); }), 4},
        Operation{"contrast", kContrast, perLane<3>([](float a, float amount, float pivot) noexcept { return contrast(a, amount, pivot); }), 2},

        Operation{"normalize", kIn, perTexel([](const Texels& in) noexcept { const float length = std::sqrt(dot(in[0], in[0], in.lanes(0))); return Texel{in[0][0] / length, in[0][1] / length, in[0][2] / length, in[0][3] / length}; }), 6},
        Operation{"magnitude", kInOfAny, perTexel([](const Texels& in) noexcept { return fill(std::sqrt(dot(in[0], in[0], in.lanes(0)))); }), 4},
        Operation{"distance", kPairOfAny, perTexel([](const Texels& in) noexcept { const Texel way{in[0][0] - in[1][0], in[0][1] - in[1][1], in[0][2] - in[1][2], in[0][3] - in[1][3]}; return fill(std::sqrt(dot(way, way, std::max(in.lanes(0), in.lanes(1))))); }), 5},
        Operation{"dotproduct", kPairOfAny, perTexel([](const Texels& in) noexcept { return fill(dot(in[0], in[1], std::max(in.lanes(0), in.lanes(1)))); }), 2},
        Operation{"crossproduct", kPairOfThree, perTexel([](const Texels& in) noexcept { const Texel& a = in[0]; const Texel& b = in[1]; return Texel{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }), 3},
        Operation{"rotate2d", kRotate2D, perTexel([](const Texels& in) noexcept { const math::Vec2 turned = rotate(in.vector(0), in.number(1)); return Texel{turned.x, turned.y}; }), 20},
        Operation{"rotate3d", kRotate3D, perTexel([](const Texels& in) noexcept { return rotate(in[0], in.number(1), in[2]); }), 30},
        Operation{"place2d", kPlace, perTexel([](const Texels& in) noexcept { return place(in); }), 30},
        Operation{"reflect", kReflect, perTexel([](const Texels& in) noexcept { const float twice = 2.0F * dot(in[0], in[1], 3); return Texel{in[0][0] - in[1][0] * twice, in[0][1] - in[1][1] * twice, in[0][2] - in[1][2] * twice}; }), 4},
        Operation{"refract", kRefract, perTexel([](const Texels& in) noexcept { return refract(in); }), 10},

        Operation{"luminance", kLuminance, perTexel([](const Texels& in) noexcept { const float light = dot(in[0], in[1], 3); return Texel{light, light, light, in[0][3]}; }), 2},
        Operation{"rgbtohsv", kIn, perTexel([](const Texels& in) noexcept { return toHsv(in[0]); }), 10},
        Operation{"hsvtorgb", kIn, perTexel([](const Texels& in) noexcept { return fromHsv(in[0]); }), 10},
        Operation{"hsvadjust", kHsvAdjust, perTexel([](const Texels& in) noexcept { return adjustHsv(in[0], in[1][0], in[1][1], in[1][2]); }), 20},
        Operation{"saturate", kSaturate, perTexel([](const Texels& in) noexcept { return saturate(in[0], in.number(1), in[2]); }), 4},
        Operation{"colorcorrect", kColorCorrect, perTexel([](const Texels& in) noexcept { return correctColor(in); }), 100},
        Operation{"premult", kInOfBlack, perTexel([](const Texels& in) noexcept { const Texel& color = in[0]; return Texel{color[0] * color[3], color[1] * color[3], color[2] * color[3], color[3]}; })},
        Operation{"unpremult", kInOfBlack, perTexel([](const Texels& in) noexcept { const Texel& color = in[0]; return Texel{color[0] / color[3], color[1] / color[3], color[2] / color[3], color[3]}; }), 2},

        Operation{"plus", kBlend, perLane<3>([](float over, float under, float share) noexcept { return mix(under, under + over, share); }), 2},
        Operation{"minus", kBlend, perLane<3>([](float over, float under, float share) noexcept { return mix(under, under - over, share); }), 2},
        Operation{"difference", kBlend, perLane<3>([](float over, float under, float share) noexcept { return mix(under, std::abs(under - over), share); }), 2},
        Operation{"burn", kBlend, perLane<3>([](float over, float under, float share) noexcept { return std::abs(over) < 1e-6F ? 0.0F : mix(under, 1.0F - (1.0F - under) / over, share); }), 3},
        Operation{"dodge", kBlend, perLane<3>([](float over, float under, float share) noexcept { return std::abs(1.0F - over) < 1e-6F ? 0.0F : mix(under, under / (1.0F - over), share); }), 3},
        Operation{"screen", kBlend, perLane<3>([](float over, float under, float share) noexcept { return mix(under, 1.0F - (1.0F - over) * (1.0F - under), share); }), 3},
        Operation{"overlay", kBlend, perLane<3>([](float over, float under, float share) noexcept { return mix(under, overlay(over, under), share); }), 3},
        Operation{"disjointover", kBlend, perTexel([](const Texels& in) noexcept { return blend(coverDisjoint(in[0], in[1]), in[1], in.number(2)); }), 5},
        Operation{"in", kBlend, perTexel([](const Texels& in) noexcept { return blend(blend(in[0], Texel{}, in[1][3]), in[1], in.number(2)); }), 3},
        Operation{"mask", kBlend, perTexel([](const Texels& in) noexcept { return blend(blend(in[1], Texel{}, in[0][3]), in[1], in.number(2)); }), 3},
        Operation{"matte", kBlend, perTexel([](const Texels& in) noexcept { const Texel& over = in[0]; return blend(blend(Texel{over[0], over[1], over[2], 1.0F}, in[1], over[3]), in[1], in.number(2)); }), 3},
        Operation{"out", kBlend, perTexel([](const Texels& in) noexcept { return blend(blend(in[0], Texel{}, 1.0F - in[1][3]), in[1], in.number(2)); }), 3},
        Operation{"over", kBlend, perTexel([](const Texels& in) noexcept { const Texel& over = in[0]; const Texel& under = in[1]; const float rest = 1.0F - over[3]; return blend(Texel{over[0] + under[0] * rest, over[1] + under[1] * rest, over[2] + under[2] * rest, over[3] + under[3] * rest}, under, in.number(2)); }), 3},
        Operation{"inside", kInside, perLane<2>([](float a, float mask) noexcept { return a * mask; })},
        Operation{"outside", kOutside, perLane<2>([](float a, float mask) noexcept { return a * (1.0F - mask); })},
        Operation{"mix", kMix, perLane<3>([](float over, float under, float share) noexcept { return mix(under, over, share); }), 2},

        Operation{"ifgreater", kIfGreater, perLane<4>([](float first, float second, float a, float b) noexcept { return first > second ? a : b; }), 1, 0, Role::Compare},
        Operation{"ifgreatereq", kIfGreater, perLane<4>([](float first, float second, float a, float b) noexcept { return first >= second ? a : b; }), 1, 0, Role::Compare},
        Operation{"ifequal", kIfEqual, perLane<4>([](float first, float second, float a, float b) noexcept { return first == second ? a : b; }), 1, 0, Role::Compare},
        Operation{"switch", kSwitch, perTexel([](const Texels& in) noexcept { const int which = std::max(in.whole(0), 0); return which < 10 ? in[1 + static_cast<std::size_t>(which)] : Texel{}; }), 2},
        Operation{"and", kSum, perLane<2>([](float a, float b) noexcept { return a != 0.0F && b != 0.0F ? 1.0F : 0.0F; })},
        Operation{"or", kSum, perLane<2>([](float a, float b) noexcept { return a != 0.0F || b != 0.0F ? 1.0F : 0.0F; })},
        Operation{"xor", kSum, perLane<2>([](float a, float b) noexcept { return (a != 0.0F) != (b != 0.0F) ? 1.0F : 0.0F; })},
        Operation{"not", kIn, perLane<1>([](float a) noexcept { return a == 0.0F ? 1.0F : 0.0F; })},

        Operation{"convert", kInOfAny, &convert},
        Operation{"combine2", kPairOfAny, &combinePair},
        Operation{"combine3", kCombine, perTexel([](const Texels& in) noexcept { return Texel{in.number(0), in.number(1), in.number(2)}; })},
        Operation{"combine4", kCombine, perTexel([](const Texels& in) noexcept { return Texel{in.number(0), in.number(1), in.number(2), in.number(3)}; })},
        Operation{"extract", kExtract, perTexel([](const Texels& in) noexcept { return fill(in[0][static_cast<std::size_t>(std::clamp(in.whole(1), 0, 3))]); })},

        Operation{"ramp", kRamp, perTexel([](const Texels& in) noexcept { return pickRamp(in); }), 40},
        Operation{"ramp_gradient", kRampPart, perTexel([](const Texels& in) noexcept { return pickRampPart(in); }), 8},
        Operation{"ramplr", kRampAcross, perTexel([](const Texels& in) noexcept { return blend(in[1], in[0], clamp(in[2][0], 0.0F, 1.0F)); }), 2},
        Operation{"ramptb", kRampDown, perTexel([](const Texels& in) noexcept { return blend(in[1], in[0], clamp(in[2][1], 0.0F, 1.0F)); }), 2},
        Operation{"ramp4", kRampOfFour, perTexel([](const Texels& in) noexcept { const float across = clamp(in[4][0], 0.0F, 1.0F); return blend(blend(in[3], in[2], across), blend(in[1], in[0], across), clamp(in[4][1], 0.0F, 1.0F)); }), 5},
        Operation{"splitlr", kSplitAcross, perTexel([](const Texels& in) noexcept { return in[2][0] >= in.number(3) ? in[1] : in[0]; })},
        Operation{"splittb", kSplitDown, perTexel([](const Texels& in) noexcept { return in[2][1] >= in.number(3) ? in[1] : in[0]; })},

        Operation{"noise2d", kNoise2D, &runGradient<TextureNoise3D::Space::Plane>, kPlaneWork},
        Operation{"noise3d", kNoise3D, &runGradient<TextureNoise3D::Space::Volume>, kVolumeWork},
        Operation{"fractal2d", kFractal2D, &runFractal<TextureNoise3D::Space::Plane>, 1, kPlaneWork},
        Operation{"fractal3d", kFractal3D, &runFractal<TextureNoise3D::Space::Volume>, 1, kVolumeWork},
        Operation{"cellnoise2d", kCells2D, perTexel([](const Texels& in) noexcept { return fill(TextureNoise3D::cell({in[0][0], in[0][1]}, TextureNoise3D::Space::Plane)); }), 10},
        Operation{"cellnoise3d", kCells3D, perTexel([](const Texels& in) noexcept { return fill(TextureNoise3D::cell({in[0][0], in[0][1], in[0][2]}, TextureNoise3D::Space::Volume)); }), 10},
        Operation{"worleynoise2d", kScatter2D, &runScatter<TextureNoise3D::Space::Plane>, 200},
        Operation{"worleynoise3d", kScatter3D, &runScatter<TextureNoise3D::Space::Volume>, 1000},
        Operation{"unifiednoise2d", kUnified2D, &runUnified<TextureNoise3D::Space::Plane>, 200, kVolumeWork},
        Operation{"unifiednoise3d", kUnified3D, &runUnified<TextureNoise3D::Space::Volume>, 1000, kVolumeWork},
        Operation{"randomfloat", kRandomFloat, perTexel([](const Texels& in) noexcept { return fill(range(randomize(in.number(0), in.number(3)), 0.0F, 1.0F, 1.0F, in.number(1), in.number(2), true)); }), 40},
        Operation{"randomcolor", kRandomColor, perTexel([](const Texels& in) noexcept { return randomizeColor(in); }), 60},

        Operation{"checkerboard", kCheckers, perTexel([](const Texels& in) noexcept { const math::Vec2 cell = math::Vec2::floor(readTiling(in).coordinates); return blend(in[3], in[4], TexturePatterns3D::modulo(cell.x + cell.y, 2.0F)); }), 8},
        Operation{"line", kLine, perTexel([](const Texels& in) noexcept { return fill(TexturePatterns3D::line(in.vector(0) - in.vector(1), in.number(2), in.vector(3), in.vector(4))); }), 12},
        Operation{"circle", kShape, perTexel([](const Texels& in) noexcept { return drawShape<&TexturePatterns3D::circle>(in); }), 3},
        Operation{"cloverleaf", kShape, perTexel([](const Texels& in) noexcept { return drawShape<&TexturePatterns3D::cloverleaf>(in); }), 12},
        Operation{"hexagon", kShape, perTexel([](const Texels& in) noexcept { return drawShape<&TexturePatterns3D::hexagon>(in); }), 12},
        Operation{"grid", kGrid, perTexel([](const Texels& in) noexcept { return fill(TexturePatterns3D::grid(readTiling(in), in.number(4))); }), 12},
        Operation{"crosshatch", kGrid, perTexel([](const Texels& in) noexcept { return fill(TexturePatterns3D::crosshatch(readTiling(in), in.number(4))); }), 30},
        Operation{"tiledcircles", kTiledShape, perTexel([](const Texels& in) noexcept { return tileShape(in, &TexturePatterns3D::circle, TexturePatterns3D::kHexagonalRow); }), 20},
        Operation{"tiledcloverleafs", kTiledShape, perTexel([](const Texels& in) noexcept { return tileShape(in, &TexturePatterns3D::cloverleaf, TexturePatterns3D::kSquareRow); }), 45},
        Operation{"tiledhexagons", kTiledShape, perTexel([](const Texels& in) noexcept { return tileShape(in, &TexturePatterns3D::hexagon, TexturePatterns3D::kHexagonalRow); }), 45},
    };
    // clang-format on

    struct Reason {
        std::string_view name;
        std::string_view reason;
    };

    static constexpr std::string_view kReadsPosition = "reads the position of the surface";
    static constexpr std::string_view kReadsDirection = "reads the direction of the surface";
    static constexpr std::string_view kReadsMesh = "reads the values of the vertices";
    static constexpr std::string_view kReadsTime = "reads the time";
    static constexpr std::array kReasons{Reason{"position", kReadsPosition}, Reason{"triplanarprojection", kReadsPosition}, Reason{"normal", kReadsDirection}, Reason{"tangent", kReadsDirection}, Reason{"bitangent", kReadsDirection}, Reason{"bump", kReadsDirection}, Reason{"normalmap", kReadsDirection}, Reason{"hextilednormalmap", kReadsDirection}, Reason{"geomcolor", kReadsMesh}, Reason{"geompropvalue", kReadsMesh}, Reason{"geompropvalueuniform", kReadsMesh}, Reason{"time", kReadsTime}, Reason{"frame", kReadsTime}};
};

const TextureOperations3D::Operation* TextureOperations3D::find(std::string_view name) noexcept {
    const auto* const found = std::ranges::find(Table::kOperations, name, &Operation::name);
    return found != Table::kOperations.end() ? found : nullptr;
}

std::string_view TextureOperations3D::explain(std::string_view name) noexcept {
    const auto* const found = std::ranges::find(Table::kReasons, name, &Table::Reason::name);
    return found != Table::kReasons.end() ? found->reason : std::string_view();
}

int TextureOperations3D::Texels::whole(std::size_t input) const noexcept {
    const float value = std::floor(number(input));
    return std::abs(value) < 1e9F ? static_cast<int>(value) : 0;
}

template <TextureNoise3D::Space Space> void TextureOperations3D::runGradient(std::span<const Argument> inputs, std::span<Texel> result, std::size_t lanes) noexcept {
    for (std::size_t texel = 0; texel < result.size(); ++texel) {
        const Texels in(inputs, texel);
        const Texel noise = TextureNoise3D::gradient({in[0][0], in[0][1], in[0][2]}, Space, lanes);
        for (std::size_t lane = 0; lane < noise.size(); ++lane) {
            result[texel][lane] = noise[lanes == 1 ? 0 : lane] * in[1][lane] + in.number(2);
        }
    }
}

template <TextureNoise3D::Space Space> void TextureOperations3D::runFractal(std::span<const Argument> inputs, std::span<Texel> result, std::size_t lanes) noexcept {
    for (std::size_t texel = 0; texel < result.size(); ++texel) {
        const Texels in(inputs, texel);
        const Texel noise = TextureNoise3D::fractal({in[0][0], in[0][1], in[0][2]}, Space, {.octaves = in.whole(2), .lacunarity = in.number(3), .diminish = in.number(4)}, lanes);
        for (std::size_t lane = 0; lane < noise.size(); ++lane) {
            result[texel][lane] = noise[lanes == 1 ? 0 : lane] * in[1][lane];
        }
    }
}

template <TextureNoise3D::Space Space> void TextureOperations3D::runScatter(std::span<const Argument> inputs, std::span<Texel> result, std::size_t lanes) noexcept {
    for (std::size_t texel = 0; texel < result.size(); ++texel) {
        const Texels in(inputs, texel);
        const auto wanted = in.whole(2) == 1 ? TextureNoise3D::Scatter::Solid : TextureNoise3D::Scatter::Distance;
        const Texel noise = TextureNoise3D::scatter({in[0][0], in[0][1], in[0][2]}, Space, in.number(1), wanted, std::min<std::size_t>(lanes, 3));
        result[texel] = lanes == 1 ? fill(noise[0]) : noise;
    }
}

// One noise of four kinds over scaled and moved coordinates, which a jitter apart from 1 turns, brought to the range of its output.
template <TextureNoise3D::Space Space> void TextureOperations3D::runUnified(std::span<const Argument> inputs, std::span<Texel> result, std::size_t /*lanes*/) noexcept {
    constexpr bool kFlat = Space == TextureNoise3D::Space::Plane;
    for (std::size_t texel = 0; texel < result.size(); ++texel) {
        const Texels in(inputs, texel);
        const Texel& point = in[0];
        const Texel& frequency = in[1];
        const Texel& offset = in[2];
        const float jitter = in.number(3);
        const float turn = (jitter - 1.0F) * 90000.0F;
        const Texel moved{point[0] * frequency[0] + offset[0], point[1] * frequency[1] + offset[1], kFlat ? 0.0F : point[2] * frequency[2] + offset[2]};
        Texel turned = moved;
        if constexpr (kFlat) {
            const math::Vec2 rotated = rotate(math::Vec2{moved[0], moved[1]}, turn);
            turned = {rotated.x, rotated.y};
        } else {
            turned = rotate(moved, turn, Texel{0.1F, 1.0F, 0.0F, 0.0F});
        }

        const TextureNoise3D::Point place{turned[0], turned[1], turned[2]};
        float noise = 0.0F;
        switch (in.whole(10)) {
        case 1:
            noise = TextureNoise3D::cell(place, Space);
            break;
        case 2:
            noise = TextureNoise3D::scatter({moved[0], moved[1], moved[2]}, Space, jitter, in.whole(11) == 1 ? TextureNoise3D::Scatter::Solid : TextureNoise3D::Scatter::Distance, 1)[0];
            break;
        case 3: {
            const TextureNoise3D::Point deep = kFlat ? TextureNoise3D::Point{moved[0], moved[1], turn} : place;
            noise = TextureNoise3D::fractal(deep, TextureNoise3D::Space::Volume, {.octaves = in.whole(7), .lacunarity = in.number(8), .diminish = in.number(9)}, 1)[0];
            break;
        }
        default:
            noise = TextureNoise3D::gradient(place, Space, 1)[0] * 0.5F + 0.5F;
            break;
        }

        result[texel] = fill(range(noise, 0.0F, 1.0F, 1.0F, in.number(4), in.number(5), in.holds(6)));
    }
}

template <TexturePatterns3D::Shape Shape> TextureOperations3D::Texel TextureOperations3D::drawShape(const Texels& in) noexcept {
    return fill(Shape(in.vector(0) - in.vector(1), in.number(2)));
}

TextureOperations3D::Texel TextureOperations3D::tileShape(const Texels& in, TexturePatterns3D::Shape shape, float rowHeight) noexcept {
    return fill(TexturePatterns3D::tile(readTiling(in), in.number(4), shape, rowHeight));
}

TexturePatterns3D::Tiling TextureOperations3D::readTiling(const Texels& in) noexcept {
    return {.coordinates = in.vector(0) * in.vector(1) - in.vector(2), .staggered = in.holds(3)};
}

// One number fills every lane, while a longer value keeps its lanes, with an alpha of 1 where it had none.
void TextureOperations3D::convert(std::span<const Argument> inputs, std::span<Texel> result, std::size_t lanes) noexcept {
    const std::size_t given = inputs.front().lanes;
    for (std::size_t texel = 0; texel < result.size(); ++texel) {
        Texel value = inputs.front().at(texel);
        if (lanes == 1) {
            value = fill(value[0]);
        } else if (given > 1) {
            for (std::size_t lane = given; lane < value.size(); ++lane) {
                value[lane] = lane == 3 ? 1.0F : 0.0F;
            }
        }

        result[texel] = value;
    }
}

// The lanes of the first input, followed by those of the second one.
void TextureOperations3D::combinePair(std::span<const Argument> inputs, std::span<Texel> result, std::size_t /*lanes*/) noexcept {
    const std::size_t split = inputs[0].lanes;
    for (std::size_t texel = 0; texel < result.size(); ++texel) {
        Texel made = inputs[0].at(texel);
        const Texel& rest = inputs[1].at(texel);
        for (std::size_t lane = split; lane < made.size(); ++lane) {
            made[lane] = rest[lane - split];
        }

        result[texel] = made;
    }
}

TextureOperations3D::Texel TextureOperations3D::fill(float value) noexcept {
    return {value, value, value, value};
}

float TextureOperations3D::mix(float from, float to, float share) noexcept {
    return from * (1.0F - share) + to * share;
}

// The limits hold in this order for any pair of them, also one whose lower limit is the larger one.
float TextureOperations3D::clamp(float value, float low, float high) noexcept {
    return std::min(std::max(value, low), high);
}

float TextureOperations3D::sign(float value) noexcept {
    if (value == 0.0F) {
        return 0.0F;
    }

    return value > 0.0F ? 1.0F : -1.0F;
}

float TextureOperations3D::remap(float value, float inLow, float inHigh, float outLow, float outHigh) noexcept {
    return outLow + (value - inLow) * (outHigh - outLow) / (inHigh - inLow);
}

float TextureOperations3D::range(float value, float inLow, float inHigh, float gamma, float outLow, float outHigh, bool clamps) noexcept {
    const float share = (value - inLow) / (inHigh - inLow);
    const float curved = gamma == 1.0F ? share : sign(share) * std::pow(std::abs(share), 1.0F / gamma);
    const float made = outLow + curved * (outHigh - outLow);
    return clamps ? clamp(made, outLow, outHigh) : made;
}

float TextureOperations3D::contrast(float value, float amount, float pivot) noexcept {
    return (value - pivot) * amount + pivot;
}

float TextureOperations3D::overlay(float over, float under) noexcept {
    return under >= 0.5F ? 1.0F - 2.0F * (1.0F - under) * (1.0F - over) : 2.0F * over * under;
}

float TextureOperations3D::dot(const Texel& first, const Texel& second, std::size_t lanes) noexcept {
    float sum = 0.0F;
    for (std::size_t lane = 0; lane < lanes; ++lane) {
        sum += first[lane] * second[lane];
    }

    return sum;
}

TextureOperations3D::Texel TextureOperations3D::blend(const Texel& made, const Texel& under, float share) noexcept {
    return {mix(under[0], made[0], share), mix(under[1], made[1], share), mix(under[2], made[2], share), mix(under[3], made[3], share)};
}

TextureOperations3D::Texel TextureOperations3D::toHsv(const Texel& color) noexcept {
    const auto [red, green, blue, alpha] = color;
    const float value = std::max({red, green, blue});
    const float chroma = value - std::min({red, green, blue});
    const float saturation = value > 0.0F ? chroma / value : 0.0F;
    if (!(saturation > 0.0F)) {
        return {0.0F, 0.0F, value, alpha};
    }

    float hue = 4.0F + (red - green) / chroma;
    if (red >= value) {
        hue = (green - blue) / chroma;
    } else if (green >= value) {
        hue = 2.0F + (blue - red) / chroma;
    }

    hue /= 6.0F;
    return {hue < 0.0F ? hue + 1.0F : hue, saturation, value, alpha};
}

TextureOperations3D::Texel TextureOperations3D::fromHsv(const Texel& color) noexcept {
    const auto [hue, saturation, value, alpha] = color;
    if (!(saturation >= 0.0001F)) {
        return {value, value, value, alpha};
    }

    const float turn = 6.0F * (hue - std::floor(hue));
    const float sixth = std::floor(turn);
    const float within = turn - sixth;
    const float low = value * (1.0F - saturation);
    const float falling = value * (1.0F - saturation * within);
    const float rising = value * (1.0F - saturation * (1.0F - within));
    if (sixth == 0.0F) {
        return {value, rising, low, alpha};
    }

    if (sixth == 1.0F) {
        return {falling, value, low, alpha};
    }

    if (sixth == 2.0F) {
        return {low, value, rising, alpha};
    }

    if (sixth == 3.0F) {
        return {low, falling, value, alpha};
    }

    return sixth == 4.0F ? Texel{rising, low, value, alpha} : Texel{value, low, falling, alpha};
}

TextureOperations3D::Texel TextureOperations3D::adjustHsv(const Texel& color, float hue, float saturation, float value) noexcept {
    const Texel hsv = toHsv(color);
    return fromHsv({hsv[0] + hue, hsv[1] * saturation, hsv[2] * value, hsv[3]});
}

TextureOperations3D::Texel TextureOperations3D::saturate(const Texel& color, float amount, const Texel& weights) noexcept {
    const float light = dot(color, weights, 3);
    return blend(color, {light, light, light, color[3]}, amount);
}

TextureOperations3D::Texel TextureOperations3D::correctColor(const Texels& in) noexcept {
    const float lift = in.number(4);
    const float exposure = std::exp2(in.number(8));
    Texel color = saturate(adjustHsv(in[0], in.number(1), 1.0F, 1.0F), in.number(2), kLightWeights);
    for (std::size_t lane = 0; lane < 3; ++lane) {
        const float curved = range(color[lane], 0.0F, 1.0F, in.number(3), 0.0F, 1.0F, false);
        const float raised = (curved * (1.0F - lift) + lift) * in.number(5);
        color[lane] = contrast(raised, in.number(6), in.number(7)) * exposure;
    }

    return color;
}

TextureOperations3D::Texel TextureOperations3D::coverDisjoint(const Texel& over, const Texel& under) noexcept {
    const float cover = over[3] + under[3];
    float share = 1.0F;
    if (cover > 1.0F) {
        if (std::abs(under[3]) < 1e-6F) {
            return {0.0F, 0.0F, 0.0F, 1.0F};
        }

        share = (1.0F - over[3]) / under[3];
    }

    return {over[0] + under[0] * share, over[1] + under[1] * share, over[2] + under[2] * share, std::min(cover, 1.0F)};
}

TextureOperations3D::Texel TextureOperations3D::pickRamp(const Texels& in) noexcept {
    std::array<TexturePatterns3D::Stop, 10> stops{};
    for (std::size_t stop = 0; stop < stops.size(); ++stop) {
        stops[stop] = {.place = in.number(4 + stop * 2), .color = in[5 + stop * 2]};
    }

    const int count = std::clamp(in.whole(3), 2, static_cast<int>(stops.size()));
    const auto direction = static_cast<TexturePatterns3D::Direction>(std::clamp(in.whole(1), 0, 3));
    const auto interpolation = static_cast<TexturePatterns3D::Interpolation>(std::clamp(in.whole(2), 0, 2));
    return TexturePatterns3D::ramp(TexturePatterns3D::measureRamp(in.vector(0), direction), std::span(stops).first(static_cast<std::size_t>(count)), interpolation);
}

TextureOperations3D::Texel TextureOperations3D::pickRampPart(const Texels& in) noexcept {
    if (in.number(7) >= in.number(8)) {
        return in[6];
    }

    const auto interpolation = static_cast<TexturePatterns3D::Interpolation>(std::clamp(in.whole(5), 0, 2));
    return TexturePatterns3D::rampPart(in.number(0), {.place = in.number(1), .color = in[3]}, {.place = in.number(2), .color = in[4]}, interpolation, in[6]);
}

// The order 0 scales, turns and moves the coordinates around the pivot, and any other order moves, turns and scales them.
TextureOperations3D::Texel TextureOperations3D::place(const Texels& in) noexcept {
    const math::Vec2 pivot = in.vector(1);
    const math::Vec2 scale = in.vector(2);
    const math::Vec2 offset = in.vector(4);
    const math::Vec2 fromPivot = in.vector(0) - pivot;
    const bool scalesFirst = in.whole(5) < 1;
    const math::Vec2 placed = scalesFirst ? rotate(fromPivot / scale, in.number(3)) - offset : rotate(fromPivot - offset, in.number(3)) / scale;
    return {placed.x + pivot.x, placed.y + pivot.y};
}

math::Vec2 TextureOperations3D::rotate(math::Vec2 point, float degrees) noexcept {
    const float angle = math::Math::radians(degrees);
    const float sine = std::sin(angle);
    const float cosine = std::cos(angle);
    return {cosine * point.x + sine * point.y, cosine * point.y - sine * point.x};
}

// The node turns the other way around its axis than a rotation of a right-handed space, as it does in the plane.
TextureOperations3D::Texel TextureOperations3D::rotate(const Texel& point, float degrees, const Texel& axis) noexcept {
    const float angle = -math::Math::radians(degrees);
    const math::Vec3 around = math::Vec3{axis[0], axis[1], axis[2]} / std::sqrt(dot(axis, axis, 3));
    const math::Vec3 from{point[0], point[1], point[2]};
    const float sine = std::sin(angle);
    const float cosine = std::cos(angle);
    const math::Vec3 turned = from * cosine + math::Vec3::cross(around, from) * sine + around * (math::Vec3::dot(around, from) * (1.0F - cosine));
    return {turned.x, turned.y, turned.z};
}

TextureOperations3D::Texel TextureOperations3D::refract(const Texels& in) noexcept {
    const Texel& ray = in[0];
    const Texel& normal = in[1];
    const float ior = in.number(2);
    const float facing = dot(ray, normal, 3);
    const float rest = 1.0F - ior * ior * (1.0F - facing * facing);
    if (rest < 0.0F) {
        return {};
    }

    const float along = ior * facing + std::sqrt(rest);
    return {ray[0] * ior - normal[0] * along, ray[1] * ior - normal[1] * along, ray[2] * ior - normal[2] * along};
}

float TextureOperations3D::randomize(float value, float seed) noexcept {
    return TextureNoise3D::cell({value * 4096.0F, seed}, TextureNoise3D::Space::Plane);
}

// The hue, the saturation and the brightness take a random value each, from seeds far from each other.
TextureOperations3D::Texel TextureOperations3D::randomizeColor(const Texels& in) noexcept {
    const float value = in.number(0);
    const float seed = in.number(7);
    const float hue = randomize(value, std::ceil(seed + 413.3F));
    const float saturation = randomize(value, std::ceil(seed + 1522.4F));
    const float brightness = randomize(value, std::ceil(seed + 1813.8F));
    return fromHsv({mix(in.number(1), in.number(2), hue), mix(in.number(3), in.number(4), saturation), mix(in.number(5), in.number(6), brightness), 1.0F});
}

} // namespace haylen::procedural3d
