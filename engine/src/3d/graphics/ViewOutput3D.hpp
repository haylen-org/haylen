#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/FramePass.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Lands the light of a view in its destination, through its tone mapping or as the colors that its effects of the display wrote.
class ViewOutput3D final {
  public:
    // The block of the output program, whose rows `output3d.glsl` describes.
    struct OutputBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> area{};
        std::array<float, 4> gradeRed{};
        std::array<float, 4> gradeGreen{};
        std::array<float, 4> gradeBlue{};
        std::array<float, 4> lift{};
        std::array<float, 4> inverseGamma{};
        std::array<float, 4> gain{};
        std::array<float, 4> lookSlope{};
        std::array<float, 4> lookPower{};
        std::array<float, 4> lut{};
        std::array<std::array<float, 4>, 3> toOutput{};
        std::array<std::array<float, 4>, 3> fromOutput{};
        std::array<float, 4> outputSpace{};
        std::array<float, 4> toneSettings{};
        std::array<float, 4> display{};
    };

    // The turn of the pass in clip space, which the vertex stages of the output, the resolve and the other passes over a whole image take.
    struct TurnBlock {
        std::array<float, 4> turn{};
    };

    // The block of the copies of the colors of a view whose camera runs effects of the display or the output, whose rows `present3d.glsl` describes.
    struct PresentBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> area{};
        std::array<float, 4> display{};
    };

    static constexpr int kOutputBlock = 0;
    static constexpr int kTurnBlock = 1;

    explicit ViewOutput3D(RendererState3D& state) noexcept : shared(state) {}

    void drawOutput(const ViewState3D& view, const graphics::FramePass& pass, bool over, const TurnBlock& turn);
    void presentColors(const ViewState3D& view, const graphics::FramePass& pass, bool over, const TurnBlock& turn);
    [[nodiscard]] gpu::Device::Bindings makeOutputBindings(const ViewState3D& view);
    void preparePresentShader();

    // The pipeline of a program that covers an area of a destination in place of what lies there, such as a scene transition.
    [[nodiscard]] gpu::Device::Pipeline getCoverPipeline(graphics::Shader& shader, std::string_view program, const graphics::FramePass& pass);
    [[nodiscard]] static OutputBlock makeOutputBlock(const ViewState3D& view);
    [[nodiscard]] gpu::Device::Pipeline getOutputPipeline(const graphics::FramePass& pass, bool over, const graphics::Shader& tone, unsigned variant, gpu::Device::ColorMask channels);
    [[nodiscard]] gpu::Device::Pipeline getOutputPipeline(const gpu::Device::ColorTarget& color, const graphics::FramePass& pass, const graphics::Shader& tone, unsigned variant, core::SerialQueue* queue);
    void prepareOutput(const ViewState3D& view);

    [[nodiscard]] std::optional<graphics::Shader>& getPresentShader() noexcept {
        return presentShader;
    }

  private:
    // The slope, the power and the saturation of each look of AgX, as the looks of Blender give them.
    struct AgxLookValues {
        math::Vec3 slope;
        math::Vec3 power;
        float saturation = 1.0F;
    };

    static constexpr std::array<AgxLookValues, 3> kAgxLooks{{{{1.0F, 1.0F, 1.0F}, {1.0F, 1.0F, 1.0F}, 1.0F}, {{1.0F, 1.0F, 1.0F}, {1.35F, 1.35F, 1.35F}, 1.4F}, {{1.0F, 0.9F, 0.5F}, {0.8F, 0.8F, 0.8F}, 0.8F}}};

    [[nodiscard]] gpu::Device::Pipeline getPresentPipeline(const graphics::FramePass& pass, bool over, bool adds, bool layer, gpu::Device::ColorMask channels);
    [[nodiscard]] static gpu::Device::ColorTarget makeDestinationTarget(const graphics::FramePass& pass, bool over, gpu::Device::ColorMask channels) noexcept;

    RendererState3D& shared;
    std::optional<graphics::Shader> presentShader;
};

} // namespace haylen::graphics3d
