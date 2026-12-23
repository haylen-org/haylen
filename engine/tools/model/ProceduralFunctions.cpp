#include "model/ProceduralFunctions.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"

namespace haylen::tools::model {

// clang-format off
struct ProceduralFunctions::Table {
    static constexpr std::array kSnippets{
        // The three words of a hash mix before the fourth value joins them, and at its end.
        Snippet{"$mix", R"(first = (first - third) ^ (third << 4u | third >> 28u);
third += second;
second = (second - first) ^ (first << 6u | first >> 26u);
first += third;
third = (third - second) ^ (second << 8u | second >> 24u);
second += first;
first = (first - third) ^ (third << 16u | third >> 16u);
third += second;
second = (second - first) ^ (first << 19u | first >> 13u);
first += third;
third = (third - second) ^ (second << 4u | second >> 28u);
second += first;)"},
        Snippet{"$finish", R"(third = (third ^ second) - (second << 14u | second >> 18u);
first = (first ^ third) - (third << 11u | third >> 21u);
second = (second ^ first) - (first << 25u | first >> 7u);
third = (third ^ second) - (second << 16u | second >> 16u);
first = (first ^ third) - (third << 4u | third >> 28u);
second = (second ^ first) - (first << 14u | first >> 18u);
third = (third ^ second) - (second << 24u | second >> 8u);)"},

        // The cell of a point, where a coordinate that a float cannot tell from its neighbors falls into the cell 0.
        Snippet{"$plane_cell", R"(vec2 cell = floor(a);
cell *= vec2(lessThan(abs(cell), vec2(1073741824.0)));)"},
        Snippet{"$volume_cell", R"(vec3 cell = floor(a);
cell *= vec3(lessThan(abs(cell), vec3(1073741824.0)));)"},

        // The distances to the three nearest of the points that the cells around a point hold, squared, and the way to the nearest one.
        Snippet{"$plane_search", R"($plane_cell
vec2 local = a - cell;
ivec2 corner = ivec2(cell);
vec3 nearest = vec3(1000000.0);
vec2 way = vec2(0.0);
for (int across = -1; across <= 1; ++across) {
    for (int down = -1; down <= 1; ++down) {
        uvec2 first = uvec2(uint(corner.x + across) + 0xDEADBF08u);
        uvec2 second = uvec2(uint(corner.y + down) + 0xDEADBF08u);
        uvec2 third = uvec2(0u, 1u) + 0xDEADBF08u;
        $finish
        vec2 offset = (vec2(third) / 4294967296.0 - 0.5) * b + 0.5;
        vec2 reach = vec2(float(across), float(down)) + offset - local;
        float squared = dot(reach, reach);
        if (squared < nearest.x) {
            nearest = vec3(squared, nearest.xy);
            way = reach;
        } else if (squared < nearest.y) {
            nearest = vec3(nearest.x, squared, nearest.y);
        } else if (squared < nearest.z) {
            nearest.z = squared;
        }
    }
})"},
        Snippet{"$volume_search", R"($volume_cell
vec3 local = a - cell;
ivec3 corner = ivec3(cell);
vec3 nearest = vec3(1000000.0);
vec3 way = vec3(0.0);
for (int across = -1; across <= 1; ++across) {
    for (int down = -1; down <= 1; ++down) {
        for (int deep = -1; deep <= 1; ++deep) {
            uvec3 first = uvec3(uint(corner.x + across) + 0xDEADBF0Cu);
            uvec3 second = uvec3(uint(corner.y + down) + 0xDEADBF0Cu);
            uvec3 third = uvec3(uint(corner.z + deep) + 0xDEADBF0Cu);
            $mix
            first += uvec3(0u, 1u, 2u);
            $finish
            vec3 offset = (vec3(third) / 4294967296.0 - 0.5) * b + 0.5;
            vec3 reach = vec3(float(across), float(down), float(deep)) + offset - local;
            float squared = dot(reach, reach);
            if (squared < nearest.x) {
                nearest = vec3(squared, nearest.xy);
                way = reach;
            } else if (squared < nearest.y) {
                nearest = vec3(nearest.x, squared, nearest.y);
            } else if (squared < nearest.z) {
                nearest.z = squared;
            }
        }
    }
})"},

        // The place of a point in its cell from -1 to 1, with every second row half a cell aside when it is staggered.
        Snippet{"$tile_place", R"(vec2 tile = a * b - c;
float aside = d != 0.0 && fract(tile.y * 0.5) > 0.5 ? 0.5 : 0.0;
vec2 place = fract(tile + vec2(aside, 0.0)) * 2.0 - 1.0;)"},
    };

    static constexpr std::array kFunctions{
        Function{.name = "add", .ports = "nn", .code = "return a + b;", .isSmooth = true},
        Function{.name = "subtract", .ports = "nn", .code = "return a - b;", .isSmooth = true},
        Function{.name = "multiply", .ports = "nn", .code = "return a * b;", .isSmooth = true},
        Function{.name = "divide", .ports = "nn", .code = "return a / b;", .isSmooth = true},
        Function{.name = "modulo", .ports = "nn", .code = "return a - b * floor(a / b);"},
        Function{.name = "fract", .ports = "n", .code = "return fract(a);"},
        Function{.name = "invert", .ports = "nn", .code = "return b - a;", .isSmooth = true},
        Function{.name = "absval", .ports = "n", .code = "return abs(a);"},
        Function{.name = "floor", .ports = "n", .code = "return floor(a);"},
        Function{.name = "ceil", .ports = "n", .code = "return ceil(a);"},
        Function{.name = "round", .ports = "n", .code = "return sign(a) * floor(abs(a) + 0.5);"},
        Function{.name = "power", .form = Form::Lanes, .ports = "nn", .code = "$b == 0.0 ? 1.0 : $a < 0.0 && fract($b) != 0.0 ? 0.0 : pow(abs($a), $b) * ($a < 0.0 && mod($b, 2.0) == 1.0 ? -1.0 : 1.0)"},
        Function{.name = "safepower", .form = Form::Lanes, .ports = "nn", .code = "$a == 0.0 ? 0.0 : sign($a) * pow(abs($a), $b)"},
        Function{.name = "sin", .ports = "n", .code = "return sin(a);"},
        Function{.name = "cos", .ports = "n", .code = "return cos(a);"},
        Function{.name = "tan", .ports = "n", .code = "return tan(a);"},
        Function{.name = "asin", .ports = "n", .code = "return asin(a);"},
        Function{.name = "acos", .ports = "n", .code = "return acos(a);"},
        Function{.name = "atan2", .ports = "nn", .code = "return atan(a, b);"},
        Function{.name = "sqrt", .ports = "n", .code = "return sqrt(a);"},
        Function{.name = "ln", .ports = "n", .code = "return log(a);"},
        Function{.name = "exp", .ports = "n", .code = "return exp(a);"},
        Function{.name = "sign", .ports = "n", .code = "return sign(a);"},
        Function{.name = "clamp", .ports = "nnn", .code = "return min(max(a, b), c);"},
        Function{.name = "min", .ports = "nn", .code = "return min(a, b);"},
        Function{.name = "max", .ports = "nn", .code = "return max(a, b);"},
        Function{.name = "trianglewave", .ports = "n", .code = "return 0.5 - abs(fract(abs(a)) - 0.5);"},
        Function{.name = "remap", .ports = "nnnnn", .code = "return d + (a - b) * (e - d) / (c - b);", .isSmooth = true},
        Function{.name = "range", .ports = "nnnnnn1", .code = R"($type share = (a - b) / (c - b);
if (d != $type(1.0)) {
    share = sign(share) * pow(abs(share), 1.0 / d);
}
$type made = e + share * (f - e);
return g != 0.0 ? min(max(made, e), f) : made;)"},
        Function{.name = "smoothstep", .form = Form::Lanes, .ports = "nnn", .code = "$a >= $c ? 1.0 : $a <= $b ? 0.0 : smoothstep($b, $c, $a)"},
        Function{.name = "contrast", .ports = "nnn", .code = "return (a - c) * b + c;", .isSmooth = true},

        Function{.name = "normalize", .ports = "n", .code = "return a / length(a);", .followsInputs = true},
        Function{.name = "magnitude", .ports = "n", .lanes = '1', .code = "return length(a);", .followsInputs = true},
        Function{.name = "distance", .ports = "nn", .lanes = '1', .code = "return distance(a, b);", .followsInputs = true},
        Function{.name = "dotproduct", .ports = "nn", .lanes = '1', .code = "return dot(a, b);", .followsInputs = true},
        Function{.name = "crossproduct", .ports = "33", .lanes = '3', .code = "return cross(a, b);"},
        Function{.name = "rotate2d", .ports = "21", .lanes = '2', .code = R"(float angle = b * 0.01745329252;
return vec2(cos(angle) * a.x + sin(angle) * a.y, cos(angle) * a.y - sin(angle) * a.x);)", .isSmooth = true},
        Function{.name = "rotate3d", .ports = "313", .lanes = '3', .code = R"(float angle = b * -0.01745329252;
vec3 axis = c / length(c);
return a * cos(angle) + cross(axis, a) * sin(angle) + axis * (dot(axis, a) * (1.0 - cos(angle)));)"},
        Function{.name = "place2d", .ports = "222121", .lanes = '2', .code = R"(float angle = d * 0.01745329252;
bool scales = floor(f) < 1.0;
vec2 way = scales ? (a - b) / c : a - b - e;
vec2 turned = vec2(cos(angle) * way.x + sin(angle) * way.y, cos(angle) * way.y - sin(angle) * way.x);
return (scales ? turned - e : turned / c) + b;)", .isSmooth = true},
        Function{.name = "reflect", .ports = "33", .lanes = '3', .code = "return a - b * (2.0 * dot(a, b));"},
        Function{.name = "refract", .ports = "331", .lanes = '3', .code = R"(float facing = dot(a, b);
float left = 1.0 - c * c * (1.0 - facing * facing);
return left < 0.0 ? vec3(0.0) : a * c - b * (c * facing + sqrt(max(left, 0.0)));)"},

        Function{.name = "luminance", .form = Form::Color, .ports = "33", .lanes = '3', .code = "return vec3(dot(a, b));"},
        Function{.name = "rgbtohsv", .form = Form::Color, .ports = "3", .lanes = '3', .code = R"(float value = max(a.x, max(a.y, a.z));
float chroma = value - min(a.x, min(a.y, a.z));
if (!(value > 0.0 && chroma > 0.0)) {
    return vec3(0.0, 0.0, value);
}
float hue = 4.0 + (a.x - a.y) / chroma;
if (a.x >= value) {
    hue = (a.y - a.z) / chroma;
} else if (a.y >= value) {
    hue = 2.0 + (a.z - a.x) / chroma;
}
hue /= 6.0;
return vec3(hue < 0.0 ? hue + 1.0 : hue, chroma / value, value);)"},
        Function{.name = "hsvtorgb", .form = Form::Color, .ports = "3", .lanes = '3', .code = R"(if (!(a.y >= 0.0001)) {
    return vec3(a.z);
}
float turn = 6.0 * fract(a.x);
float sixth = floor(turn);
float low = a.z * (1.0 - a.y);
float falling = a.z * (1.0 - a.y * (turn - sixth));
float rising = a.z * (1.0 - a.y * (1.0 - turn + sixth));
if (sixth == 0.0) {
    return vec3(a.z, rising, low);
}
if (sixth == 1.0) {
    return vec3(falling, a.z, low);
}
if (sixth == 2.0) {
    return vec3(low, a.z, rising);
}
if (sixth == 3.0) {
    return vec3(low, falling, a.z);
}
return sixth == 4.0 ? vec3(rising, low, a.z) : vec3(a.z, low, falling);)"},
        Function{.name = "hsv_shift", .form = Form::Color, .ports = "33", .lanes = '3', .code = "return vec3(a.x + b.x, a.yz * b.yz);"},
        Function{.name = "saturate", .form = Form::Color, .ports = "313", .lanes = '3', .code = "return mix(vec3(dot(a, c)), a, b);"},
        Function{.name = "color_curve", .form = Form::Color, .ports = "3111111", .lanes = '3', .code = R"(vec3 curved = b == 1.0 ? a : sign(a) * pow(abs(a), vec3(1.0 / b));
vec3 raised = (curved * (1.0 - c) + c) * d;
return ((raised - f) * e + f) * exp2(g);)"},
        Function{.name = "premult", .ports = "4", .lanes = '4', .code = "return vec4(a.xyz * a.w, a.w);"},
        Function{.name = "unpremult", .ports = "4", .lanes = '4', .code = "return vec4(a.xyz / a.w, a.w);"},

        Function{.name = "plus", .ports = "nn1", .code = "return mix(b, b + a, c);"},
        Function{.name = "minus", .ports = "nn1", .code = "return mix(b, b - a, c);"},
        Function{.name = "difference", .ports = "nn1", .code = "return mix(b, abs(b - a), c);"},
        Function{.name = "burn", .form = Form::Lanes, .ports = "nn1", .code = "abs($a) < 0.000001 ? 0.0 : mix($b, 1.0 - (1.0 - $b) / $a, $c)"},
        Function{.name = "dodge", .form = Form::Lanes, .ports = "nn1", .code = "abs(1.0 - $a) < 0.000001 ? 0.0 : mix($b, $b / (1.0 - $a), $c)"},
        Function{.name = "screen", .ports = "nn1", .code = "return mix(b, 1.0 - (1.0 - a) * (1.0 - b), c);"},
        Function{.name = "overlay", .form = Form::Lanes, .ports = "nn1", .code = "mix($b, $b >= 0.5 ? 1.0 - 2.0 * (1.0 - $b) * (1.0 - $a) : 2.0 * $a * $b, $c)"},
        Function{.name = "disjointover", .ports = "441", .lanes = '4', .code = R"(float cover = a.w + b.w;
vec4 made = vec4(0.0, 0.0, 0.0, 1.0);
if (!(cover > 1.0 && abs(b.w) < 0.000001)) {
    float share = cover > 1.0 ? (1.0 - a.w) / b.w : 1.0;
    made = vec4(a.xyz + b.xyz * share, min(cover, 1.0));
}
return mix(b, made, c);)"},
        Function{.name = "in", .ports = "441", .lanes = '4', .code = "return mix(b, a * b.w, c);"},
        Function{.name = "mask", .ports = "441", .lanes = '4', .code = "return mix(b, b * a.w, c);"},
        Function{.name = "matte", .ports = "441", .lanes = '4', .code = "return mix(b, mix(b, vec4(a.xyz, 1.0), a.w), c);"},
        Function{.name = "out", .ports = "441", .lanes = '4', .code = "return mix(b, a * (1.0 - b.w), c);"},
        Function{.name = "over", .ports = "441", .lanes = '4', .code = "return mix(b, a + b * (1.0 - a.w), c);"},
        Function{.name = "inside", .ports = "n1", .code = "return a * b;"},
        Function{.name = "outside", .ports = "n1", .code = "return a * (1.0 - b);"},
        Function{.name = "mix", .ports = "nnn", .code = "return mix(b, a, c);"},

        Function{.name = "ifgreater", .ports = "11nn", .code = "return a > b ? c : d;"},
        Function{.name = "ifgreatereq", .ports = "11nn", .code = "return a >= b ? c : d;"},
        Function{.name = "ifequal", .ports = "11nn", .code = "return a == b ? c : d;"},
        Function{.name = "switch", .ports = "1nnnnnnnnnn", .code = R"(float which = max(floor(a), 0.0);
if (which < 5.0) {
    return which == 0.0 ? b : which == 1.0 ? c : which == 2.0 ? d : which == 3.0 ? e : f;
}
if (which < 10.0) {
    return which == 5.0 ? g : which == 6.0 ? h : which == 7.0 ? i : which == 8.0 ? j : k;
}
return $type(0.0);)"},
        Function{.name = "and", .form = Form::Lanes, .ports = "nn", .code = "$a != 0.0 && $b != 0.0 ? 1.0 : 0.0"},
        Function{.name = "or", .form = Form::Lanes, .ports = "nn", .code = "$a != 0.0 || $b != 0.0 ? 1.0 : 0.0"},
        Function{.name = "xor", .form = Form::Lanes, .ports = "nn", .code = "($a != 0.0) != ($b != 0.0) ? 1.0 : 0.0"},
        Function{.name = "not", .form = Form::Lanes, .ports = "n", .code = "$a == 0.0 ? 1.0 : 0.0"},

        Function{.name = "ramp_place", .ports = "21", .lanes = '1', .code = R"(vec2 way = a - 0.5;
float direction = clamp(floor(b), 0.0, 3.0);
if (direction == 1.0) {
    return atan(way.x, way.y) / 6.28319 + 0.5;
}
if (direction == 2.0) {
    return length(way * 1.414);
}
return direction == 3.0 ? 2.0 * max(abs(way.x), abs(way.y)) : a.x;)"},
        Function{.name = "ramp_gradient", .ports = "111441411", .lanes = '4', .code = R"(if (h >= i || !(a > b)) {
    return g;
}
float curve = clamp(floor(f), 0.0, 2.0);
if (curve == 2.0) {
    return c > a ? d : e;
}
float share = a < c ? (a - b) / (c - b) : 1.0;
return mix(d, e, curve == 1.0 ? share * share * (3.0 - 2.0 * share) : share);)"},
        Function{.name = "ramplr", .ports = "nn2", .code = "return mix(a, b, clamp(c.x, 0.0, 1.0));"},
        Function{.name = "ramptb", .ports = "nn2", .code = "return mix(a, b, clamp(c.y, 0.0, 1.0));"},
        Function{.name = "ramp4", .ports = "nnnn2", .code = R"(vec2 share = clamp(e, 0.0, 1.0);
return mix(mix(a, b, share.x), mix(c, d, share.x), share.y);)"},
        Function{.name = "splitlr", .ports = "nn21", .code = "return c.x >= d ? b : a;"},
        Function{.name = "splittb", .ports = "nn21", .code = "return c.y >= d ? b : a;"},

        // The sum of a gradient noise over octaves, from the hashes of the corners of each cell, where a noise of its own is one octave.
        Function{.name = "gradient_plane", .ports = "211", .code = R"(vec2 point = a;
float amplitude = 1.0;
vec3 sum = vec3(0.0);
for (int octave = 0; octave < $octaves; ++octave) {
    vec2 cell = floor(point);
    cell *= vec2(lessThan(abs(cell), vec2(1073741824.0)));
    vec2 local = point - cell;
    vec2 fade = local * local * local * (local * (local * 6.0 - 15.0) + 10.0);
    ivec2 corner = ivec2(cell);
    uvec4 first = uvec4(uvec2(ivec2(corner.x, corner.x + 1)), uvec2(ivec2(corner.x, corner.x + 1))) + 0xDEADBF04u;
    uvec4 second = uvec4(uvec2(uint(corner.y)), uvec2(uint(corner.y + 1))) + 0xDEADBF04u;
    uvec4 third = uvec4(0xDEADBF04u);
    $finish
    vec4 x = vec4(local.x, local.x - 1.0, local.x, local.x - 1.0);
    vec4 y = vec4(local.yy, local.yy - 1.0);
    vec4 weight = vec4((1.0 - fade.x) * (1.0 - fade.y), fade.x * (1.0 - fade.y), (1.0 - fade.x) * fade.y, fade.x * fade.y) * amplitude;
    $each
    {
        uvec4 bits = third >> $shift;
        vec4 steep = vec4(greaterThanEqual(bits & 7u, uvec4(4u)));
        vec4 slope = mix(x, y, steep) * (1.0 - 2.0 * vec4(bits & 1u)) + mix(y, x, steep) * (2.0 - 2.0 * vec4(bits & 2u));
        sum.$lane += dot(weight, slope);
    }
    $end
    amplitude *= c;
    point *= b;
}
return sum.$lanes * 0.6616;)"},
        Function{.name = "gradient_volume", .ports = "311", .code = R"(vec3 point = a;
float amplitude = 1.0;
vec3 sum = vec3(0.0);
for (int octave = 0; octave < $octaves; ++octave) {
    vec3 cell = floor(point);
    cell *= vec3(lessThan(abs(cell), vec3(1073741824.0)));
    vec3 local = point - cell;
    vec3 fade = local * local * local * (local * (local * 6.0 - 15.0) + 10.0);
    ivec3 corner = ivec3(cell);
    vec4 x = vec4(local.x, local.x - 1.0, local.x, local.x - 1.0);
    vec4 y = vec4(local.yy, local.yy - 1.0);
    vec4 share = vec4((1.0 - fade.x) * (1.0 - fade.y), fade.x * (1.0 - fade.y), (1.0 - fade.x) * fade.y, fade.x * fade.y) * amplitude;
    for (int side = 0; side < 2; ++side) {
        uvec4 first = uvec4(uvec2(ivec2(corner.x, corner.x + 1)), uvec2(ivec2(corner.x, corner.x + 1))) + 0xDEADBF08u;
        uvec4 second = uvec4(uvec2(uint(corner.y)), uvec2(uint(corner.y + 1))) + 0xDEADBF08u;
        uvec4 third = uvec4(uint(corner.z + side) + 0xDEADBF08u);
        $finish
        vec4 z = vec4(local.z - float(side));
        vec4 weight = share * (side == 0 ? 1.0 - fade.z : fade.z);
        $each
        {
            uvec4 bits = third >> $shift;
            uvec4 edge = bits & 15u;
            vec4 u = mix(y, x, vec4(lessThan(edge, uvec4(8u))));
            vec4 other = mix(z, x, vec4(equal(edge & 13u, uvec4(12u))));
            vec4 v = mix(other, y, vec4(lessThan(edge, uvec4(4u))));
            sum.$lane += dot(weight, u * (1.0 - 2.0 * vec4(bits & 1u)) + v * (1.0 - vec4(bits & 2u)));
        }
        $end
    }
    amplitude *= c;
    point *= b;
}
return sum.$lanes * 0.982;)"},

        // The random value of a cell, and up to three of them.
        Function{.name = "cellnoise2d", .ports = "2", .lanes = '1', .code = R"($plane_cell
uint first = uint(int(cell.x)) + 0xDEADBF04u;
uint second = uint(int(cell.y)) + 0xDEADBF04u;
uint third = 0xDEADBF04u;
$finish
return float(third) / 4294967296.0;)"},
        Function{.name = "cellnoise3d", .ports = "3", .lanes = '1', .code = R"($volume_cell
uint first = uint(int(cell.x)) + 0xDEADBF08u;
uint second = uint(int(cell.y)) + 0xDEADBF08u;
uint third = uint(int(cell.z)) + 0xDEADBF08u;
$finish
return float(third) / 4294967296.0;)"},
        Function{.name = "cells_plane", .ports = "2", .code = R"($plane_cell
uvec3 first = uvec3(uint(int(cell.x)) + 0xDEADBF08u);
uvec3 second = uvec3(uint(int(cell.y)) + 0xDEADBF08u);
uvec3 third = uvec3(0u, 1u, 2u) + 0xDEADBF08u;
$finish
return (vec3(third) / 4294967296.0).$lanes;)"},
        Function{.name = "cells_volume", .ports = "3", .code = R"($volume_cell
uvec3 first = uvec3(uint(int(cell.x)) + 0xDEADBF0Cu);
uvec3 second = uvec3(uint(int(cell.y)) + 0xDEADBF0Cu);
uvec3 third = uvec3(uint(int(cell.z)) + 0xDEADBF0Cu);
$mix
first += uvec3(0u, 1u, 2u);
$finish
return (vec3(third) / 4294967296.0).$lanes;)"},
        Function{.name = "distances_plane", .ports = "21", .code = R"($plane_search
return sqrt(nearest).$lanes;)"},
        Function{.name = "distances_volume", .ports = "31", .code = R"($volume_search
return sqrt(nearest).$lanes;)"},
        Function{.name = "nearest_plane", .ports = "21", .lanes = '2', .code = R"($plane_search
return a + way;)"},
        Function{.name = "nearest_volume", .ports = "31", .lanes = '3', .code = R"($volume_search
return a + way;)"},
        Function{.name = "random_place", .ports = "11", .lanes = '2', .code = "return vec2(a * 4096.0, b);"},

        Function{.name = "checkerboard", .ports = "22233", .lanes = '3', .code = R"(vec2 tile = floor(a * b - c);
return mix(e, d, mod(tile.x + tile.y, 2.0));)"},
        Function{.name = "line", .ports = "22122", .lanes = '1', .code = R"(vec2 along = e - d;
vec2 way = a - b - d;
float share = min(max(dot(way, along) / dot(along, along), 0.0), 1.0);
return distance(way, along * share) > c ? 0.0 : 1.0;)"},
        Function{.name = "circle", .ports = "221", .lanes = '1', .code = R"(vec2 way = a - b;
return dot(way, way) > c * c ? 0.0 : 1.0;)"},
        Function{.name = "cloverleaf", .ports = "221", .lanes = '1', .code = R"(vec2 way = abs(a - b) * 2.0;
vec2 across = way - vec2(abs(c), 0.0);
vec2 up = way - vec2(0.0, abs(c));
return min(dot(across, across), dot(up, up)) > c * c ? 0.0 : 1.0;)"},
        Function{.name = "hexagon", .ports = "221", .lanes = '1', .code = R"(vec2 way = abs(a - b).yx;
way -= vec2(-0.866025, 0.5) * (2.0 * min(dot(vec2(-0.866025, 0.5), way), 0.0));
way -= vec2(0.866025, 0.5) * (2.0 * min(dot(vec2(0.866025, 0.5), way), 0.0));
float reach = 0.57735 * c;
way -= vec2(min(max(way.x, -reach), reach), c);
return way.x + way.y > 0.0 ? 0.0 : 1.0;)"},
        Function{.name = "grid", .ports = "22211", .lanes = '1', .code = R"($tile_place
return max(abs(place.x), abs(place.y)) > 1.0 - e ? 1.0 : 0.0;)"},
        Function{.name = "crosshatch", .ports = "22211", .lanes = '1', .code = R"($tile_place
return min(abs(place.x - place.y), abs(place.x + place.y)) * 0.70710678 > e ? 0.0 : 1.0;)"},

        // The coordinates of the tiles of a pattern, the place in one tile from -1 to 1, and the place in a tile of staggered rows that stand a height apart.
        Function{.name = "tiles", .ports = "222", .lanes = '2', .code = "return a * b - c;", .isSmooth = true},
        Function{.name = "tile_middle", .ports = "2", .lanes = '2', .code = "return fract(a) * 2.0 - 1.0;"},
        Function{.name = "tile_row", .ports = "21", .lanes = '2', .code = R"(float aside = a.y - 2.0 * b * floor(a.y / (2.0 * b)) > b ? 0.5 : 0.0;
return vec2(fract(a.x + aside), a.y - b * floor(a.y / b));)"},
        Function{.name = "tiledimage", .ports = "22222", .lanes = '2', .code = "return (a * b - c) / d * e;", .isSmooth = true},

        // What an image of 8 bits holds of a value, so the surface takes the colors that its painting would hold.
        Function{.name = "hold", .form = Form::Lanes, .ports = "n", .code = "$a > 0.0 ? min($a, 1.0) : 0.0"},

        // The place of a texture of the material among its coordinates, from the rows that the engine gives it, and the light of its colors where the sampler leaves them in the curve of sRGB.
        Function{.name = "texture_place", .ports = "244", .lanes = '2', .code = "return vec2(dot(a, b.xy) + b.z, dot(a, c.xy) + c.z);"},
        Function{.name = "texture_light", .form = Form::Color, .ports = "31", .lanes = '3', .code = R"(vec3 low = a / 12.92;
vec3 high = pow((max(a, vec3(0.0)) + 0.055) / 1.055, vec3(2.4));
return b > 0.5 ? mix(high, low, vec3(lessThanEqual(a, vec3(0.04045)))) : a;)"},
    };

    // The names of one type of the shader language for each count of numbers.
    static constexpr std::array<std::string_view, 4> kTypes{"float", "vec2", "vec3", "vec4"};
};
// clang-format on

const ProceduralFunctions::Function* ProceduralFunctions::find(std::string_view name) noexcept {
    const auto found = std::ranges::find(Table::kFunctions, name, &Function::name);
    return found != Table::kFunctions.end() ? &*found : nullptr;
}

graphics3d::MaterialGraph3D::Function ProceduralFunctions::write(const Function& function, std::size_t lanes, int octaves) {
    graphics3d::MaterialGraph3D::Function made{.returns = getType(function.countLanes(lanes))};
    for (std::size_t port = 0; port < function.ports.size(); ++port) {
        made.inputs.emplace(nameInput(port), getType(function.countLanes(port, lanes)));
    }

    if (function.form == Form::Lanes) {
        made.code = writeLanes(function, lanes);
        return made;
    }

    // A snippet may hold others, which stand before it in the table.
    made.code = function.code;
    for (auto snippet = Table::kSnippets.rbegin(); snippet != Table::kSnippets.rend(); ++snippet) {
        replace(made.code, snippet->name, snippet->code);
    }

    repeatLanes(made.code, lanes);
    replace(made.code, "$lanes", kLaneNames.substr(0, lanes));
    replace(made.code, "$type", nameType(lanes));
    replace(made.code, "$octaves", std::to_string(octaves));
    return made;
}

std::string ProceduralFunctions::nameInput(std::size_t port) {
    return {static_cast<char>('a' + port)};
}

graphics3d::MaterialGraph3D::ValueType ProceduralFunctions::getType(std::size_t lanes) noexcept {
    return static_cast<graphics3d::MaterialGraph3D::ValueType>(lanes - 1);
}

std::string ProceduralFunctions::writeLanes(const Function& function, std::size_t lanes) {
    std::string code = lanes == 1 ? "return " : "return " + std::string(nameType(lanes)) + "(";
    for (std::size_t lane = 0; lane < lanes; ++lane) {
        std::string part(function.code);
        for (std::size_t port = 0; port < function.ports.size(); ++port) {
            const std::string name = nameInput(port);
            const bool isWide = function.countLanes(port, lanes) > 1;
            replace(part, "$" + name, isWide ? name + "." + kLaneNames[lane] : name);
        }

        code += (lane > 0 ? ", " : "") + part;
    }

    return code + (lanes == 1 ? ";" : ");");
}

void ProceduralFunctions::replace(std::string& text, std::string_view from, std::string_view to) {
    for (std::size_t place = text.find(from); place != std::string::npos; place = text.find(from, place + to.size())) {
        text.replace(place, from.size(), to);
    }
}

void ProceduralFunctions::repeatLanes(std::string& text, std::size_t lanes) {
    constexpr std::string_view kStart = "$each\n";
    constexpr std::string_view kEnd = "$end\n";
    const std::size_t start = text.find(kStart);
    if (start == std::string::npos) {
        return;
    }

    const std::size_t end = text.find(kEnd, start);
    const std::string block = text.substr(start + kStart.size(), end - start - kStart.size());
    std::string repeated;
    for (std::size_t lane = 0; lane < lanes; ++lane) {
        std::string part = block;
        replace(part, "$lane", kLaneNames.substr(lane, 1));
        replace(part, "$shift", std::to_string(lane * 8) + "u");
        repeated += part;
    }

    text.replace(start, end + kEnd.size() - start, repeated);
}

std::string_view ProceduralFunctions::nameType(std::size_t lanes) noexcept {
    return Table::kTypes[lanes - 1];
}

} // namespace haylen::tools::model
