#pragma once

#include <dxgi1_6.h>

#include <string_view>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::direct3d {

// The pass that shows on a swapchain of extended range what a device of Direct3D drew in extended sRGB, since Windows shows light above white only from swapchains of linear light in the primaries of sRGB, where 1 is `DisplayHeadroom::kLinearWhite` nits. One triangle covers the swapchain and reads each pixel of the drawn image, takes the sRGB curve off its color, which keeps the light above 1 and the values below 0, and scales it by the SDR white of the monitor over that white, so standard content keeps the white that the settings of Windows give it. The color is straight while the curve comes off and premultiplied again after it, so the transparent windows that DirectComposition shows keep their edges. Both devices compile its shaders through their shader compiler.
class ExtendedRange final {
  public:
    // The format of the image that the passes into a swapchain of extended range draw into, which is the format of that swapchain as well.
    static constexpr DXGI_FORMAT kColor = DXGI_FORMAT_R16G16B16A16_FLOAT;
    static constexpr DXGI_COLOR_SPACE_TYPE kColorSpace = DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709;
    static constexpr std::string_view kLabel = "haylen-extended-range";

    // The constants fill one register of four values, whose first holds the scale of the white.
    static constexpr unsigned kConstants = 4;

    ExtendedRange() = delete;

    [[nodiscard]] static Device::StageCode getVertexStage() noexcept {
        return {.source = kVertexSource, .entry = "main", .profile = "vs_5_0"};
    }

    [[nodiscard]] static Device::StageCode getFragmentStage() noexcept {
        return {.source = kFragmentSource, .entry = "main", .profile = "ps_5_0"};
    }

  private:
    static constexpr std::string_view kVertexSource = R"(
float4 main(uint index : SV_VertexID) : SV_Position {
    float2 place = float2(float((index << 1) & 2), float(index & 2));
    return float4(place.x * 2.0 - 1.0, 1.0 - place.y * 2.0, 0.0, 1.0);
}
)";

    static constexpr std::string_view kFragmentSource = R"(
cbuffer Conversion : register(b0) {
    float4 conversion;
};

Texture2D<float4> drawn : register(t0);

float4 main(float4 position : SV_Position) : SV_Target {
    float4 color = drawn.Load(int3(int2(position.xy), 0));
    float3 straight = color.a > 0.0 ? color.rgb / color.a : color.rgb;
    float3 magnitude = abs(straight);
    float3 decoded = magnitude <= 0.04045 ? magnitude / 12.92 : pow((magnitude + 0.055) / 1.055, 2.4);
    float3 light = sign(straight) * decoded * conversion.x;
    return float4(color.a > 0.0 ? light * color.a : light, color.a);
}
)";
};

} // namespace haylen::gpu::direct3d
