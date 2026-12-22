#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/SessionProvider.hpp"

namespace haylen::platform::web::xr {

class Runtime;

// A session of WebXR, which the page keeps under the id of the session. Its views come from the animation frame of the session that plays the frame of the engine, in the space that the app asked for, with the field of view that the projection of each view gives and the size of its viewport in the layer of the session. With WebGPU every view draws into its layer of the texture of the projection layer of the binding of WebXR and WebGPU, with the depth that the browser reprojects with. With WebGL2 every view draws into its texture of the projection layer of the binding of WebXR and WebGL where the browser granted the feature `layers`, and into its viewport of the framebuffer of the WebGL layer elsewhere. The composition layers are those of the binding, which a browser without the feature `layers` lacks. The bounds are the geometry of the bounded floor space, which the browser grants as `stage`.
class Session final : public haylen::xr::SessionProvider {
  public:
    // The floats of a view as the page writes them: the position, the orientation, the field of view as left, right, top and bottom angles, the width, the height and the scale of the viewport.
    static constexpr std::size_t kViewFloats = 14;
    static constexpr std::size_t kMaxViews = 4;
    static constexpr std::size_t kMaxFrameRates = 16;

    // The numbers of the image of a view as the page writes them: the kind, the color, the depth, the color format and the depth format as the values of the contract, the width, the height, the layer, the layers and the viewport from the top left.
    static constexpr std::size_t kTargetNumbers = 13;

    // The floats of the shape of a layer as the page reads them: the position, the orientation, the width and the height of a quad, the radius, the central angle and the aspect ratio of a cylinder, and the central horizontal, upper vertical and lower vertical angles of an equirect.
    static constexpr std::size_t kLayerFloats = 15;

    // The numbers of each source of input that the page writes, and the sources that a frame reads at most.
    static constexpr std::size_t kInputNumbers = 29;
    static constexpr std::size_t kMaxInputs = 8;

    // The frames after which the page lets go of the name of an image that no frame handed out since then.
    static constexpr std::uint64_t kNamedFrames = 4;

    Session(Runtime& owner, std::uint64_t value, core::ContractCallback callback);

    [[nodiscard]] haylen::xr::SessionClient::State getState() noexcept override {
        return state;
    }

    [[nodiscard]] haylen::xr::SessionClient::Frame beginFrame() override;
    [[nodiscard]] haylen::xr::SessionClient::View getView(std::uint32_t index) override;
    [[nodiscard]] haylen::xr::SessionClient::Target getTarget(std::uint32_t index) override;
    [[nodiscard]] haylen::xr::SessionClient::Location locate(haylen::xr::SessionClient::Space target, haylen::xr::SessionClient::Space base) override;
    void endFrame() override;
    [[nodiscard]] std::uint32_t getBoundsCount() noexcept override;
    [[nodiscard]] haylen::math::Vec2 getBoundsPoint(std::uint32_t index) override;
    [[nodiscard]] std::uint32_t getFrameRateCount() noexcept override;
    [[nodiscard]] float getOfferedFrameRate(std::uint32_t index) override;
    [[nodiscard]] float getFrameRate() noexcept override;
    void requestFrameRate(float rate) override;
    void requestViewScale(float scale) override;
    [[nodiscard]] float getFoveation() noexcept override;
    void setFoveation(float level) override;
    [[nodiscard]] std::uint64_t addLayer(const haylen::xr::SessionClient::LayerShape& shape) override;
    void updateLayer(std::uint64_t layer, const haylen::xr::SessionClient::LayerShape& shape) override;
    [[nodiscard]] haylen::xr::SessionClient::Target getLayerTarget(std::uint64_t layer, std::uint32_t face) override;
    void removeLayer(std::uint64_t layer) override;

    [[nodiscard]] std::uint32_t getInputCount() noexcept override {
        return inputCount;
    }

    [[nodiscard]] haylen::xr::SessionClient::InputSource getInputSource(std::uint32_t index) override;
    [[nodiscard]] std::string_view getInputProfile(std::uint32_t index) override;
    void pulse(std::uint64_t input, float strength, float seconds) override;
    void close() noexcept override;
    void release() noexcept override;

    void report(const haylen::xr::SessionClient::Event& event);

  private:
    [[nodiscard]] haylen::xr::SessionClient::Target readTarget(std::uint64_t layer, std::uint32_t index, std::string_view absent);
    [[nodiscard]] const double* findInput(std::uint32_t index) const;
    [[nodiscard]] static haylen::xr::SessionClient::Location readLocation(const double* numbers) noexcept;
    [[nodiscard]] static std::array<float, kLayerFloats> toFloats(const haylen::xr::SessionClient::LayerShape& shape) noexcept;

    Runtime& runtime;
    std::uint64_t id;
    core::ContractCallback events;
    haylen::xr::SessionClient::State state = haylen::xr::SessionClient::State::Idle;
    std::array<float, kViewFloats * kMaxViews> values{};
    std::uint32_t viewCount = 0;
    std::array<double, kInputNumbers * kMaxInputs> inputValues{};
    std::uint32_t inputCount = 0;
    std::string profile;
    std::vector<float> bounds;
    std::uint64_t frames = 0;
};

} // namespace haylen::platform::web::xr
