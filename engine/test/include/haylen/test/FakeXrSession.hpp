// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `3e609cc157df338ecf140409aebc41a57a4fbb8c53405d8de1f81d1927eb3e30`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/xr/SessionProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.xr.Session`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeXrSession final : public haylen::xr::SessionProvider {
  public:
    struct Answers {
        std::function<haylen::xr::SessionClient::State()> getState;
        std::function<haylen::xr::SessionClient::Frame()> beginFrame;
        std::function<haylen::xr::SessionClient::View(std::uint32_t index)> getView;
        std::function<haylen::xr::SessionClient::Target(std::uint32_t index)> getTarget;
        std::function<std::uint64_t(const haylen::xr::SessionClient::LayerShape& shape)> addLayer;
        std::function<void(std::uint64_t layer, const haylen::xr::SessionClient::LayerShape& shape)> updateLayer;
        std::function<haylen::xr::SessionClient::Target(std::uint64_t layer, std::uint32_t face)> getLayerTarget;
        std::function<void(std::uint64_t layer)> removeLayer;
        std::function<haylen::xr::SessionClient::Location(haylen::xr::SessionClient::Space space, haylen::xr::SessionClient::Space base)> locate;
        std::function<std::uint32_t()> getBoundsCount;
        std::function<haylen::math::Vec2(std::uint32_t index)> getBoundsPoint;
        std::function<std::uint32_t()> getInputCount;
        std::function<haylen::xr::SessionClient::InputSource(std::uint32_t index)> getInputSource;
        std::function<std::string_view(std::uint32_t index)> getInputProfile;
        std::function<void(std::uint64_t input, float strength, float seconds)> pulse;
        std::function<void(std::span<const HaylenString> extensions)> requestModels;
        std::function<std::uint32_t()> getModelCount;
        std::function<haylen::xr::SessionClient::Model(std::uint32_t index)> getModel;
        std::function<std::span<const std::byte>(std::uint64_t model)> getModelData;
        std::function<std::string_view(std::uint64_t model, std::uint32_t node)> getModelNodeName;
        std::function<haylen::xr::SessionClient::ModelNode(std::uint64_t model, std::uint32_t node)> getModelNode;
        std::function<std::uint32_t()> getActionCount;
        std::function<std::string_view(std::uint32_t index)> getActionName;
        std::function<haylen::xr::SessionClient::ActionState(std::uint32_t index)> getActionState;
        std::function<std::uint32_t()> getFeatureCount;
        std::function<std::string_view(std::uint32_t index)> getFeature;
        std::function<std::uint32_t()> getBlendModeCount;
        std::function<haylen::xr::SessionClient::BlendMode(std::uint32_t index)> getOfferedBlendMode;
        std::function<haylen::xr::SessionClient::BlendMode()> getBlendMode;
        std::function<void(haylen::xr::SessionClient::BlendMode mode)> setBlendMode;
        std::function<std::uint64_t(const haylen::xr::SessionClient::Pose& pose)> addAnchor;
        std::function<void(std::uint64_t anchor)> removeAnchor;
        std::function<std::uint64_t(const haylen::xr::SessionClient::HitTest& test)> addHitTest;
        std::function<void(std::uint64_t test)> removeHitTest;
        std::function<std::uint64_t(std::string_view name)> getNative;
        std::function<void()> endFrame;
        std::function<std::uint32_t()> getFrameRateCount;
        std::function<float(std::uint32_t index)> getOfferedFrameRate;
        std::function<float()> getFrameRate;
        std::function<void(float rate)> requestFrameRate;
        std::function<void(float scale)> requestViewScale;
        std::function<float()> getFoveation;
        std::function<void(float level)> setFoveation;
        std::function<void(float nearPlane, float farPlane)> setDepthRange;
        std::function<void()> close;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::xr::SessionClient::State getState() noexcept override {
        calls.emplace_back("getState");
        if (answers.getState) {
            return answers.getState();
        }
        return {};
    }

    [[nodiscard]] haylen::xr::SessionClient::Frame beginFrame() override {
        calls.emplace_back("beginFrame");
        if (answers.beginFrame) {
            return answers.beginFrame();
        }
        return {};
    }

    [[nodiscard]] haylen::xr::SessionClient::View getView(std::uint32_t index) override {
        calls.emplace_back("getView");
        if (answers.getView) {
            return answers.getView(index);
        }
        return {};
    }

    [[nodiscard]] haylen::xr::SessionClient::Target getTarget(std::uint32_t index) override {
        calls.emplace_back("getTarget");
        if (answers.getTarget) {
            return answers.getTarget(index);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t addLayer(const haylen::xr::SessionClient::LayerShape& shape) override {
        calls.emplace_back("addLayer");
        if (answers.addLayer) {
            return answers.addLayer(shape);
        }
        return {};
    }

    void updateLayer(std::uint64_t layer, const haylen::xr::SessionClient::LayerShape& shape) override {
        calls.emplace_back("updateLayer");
        if (answers.updateLayer) {
            answers.updateLayer(layer, shape);
        }
    }

    [[nodiscard]] haylen::xr::SessionClient::Target getLayerTarget(std::uint64_t layer, std::uint32_t face) override {
        calls.emplace_back("getLayerTarget");
        if (answers.getLayerTarget) {
            return answers.getLayerTarget(layer, face);
        }
        return {};
    }

    void removeLayer(std::uint64_t layer) override {
        calls.emplace_back("removeLayer");
        if (answers.removeLayer) {
            answers.removeLayer(layer);
        }
    }

    [[nodiscard]] haylen::xr::SessionClient::Location locate(haylen::xr::SessionClient::Space space, haylen::xr::SessionClient::Space base) override {
        calls.emplace_back("locate");
        if (answers.locate) {
            return answers.locate(space, base);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getBoundsCount() noexcept override {
        calls.emplace_back("getBoundsCount");
        if (answers.getBoundsCount) {
            return answers.getBoundsCount();
        }
        return {};
    }

    [[nodiscard]] haylen::math::Vec2 getBoundsPoint(std::uint32_t index) override {
        calls.emplace_back("getBoundsPoint");
        if (answers.getBoundsPoint) {
            return answers.getBoundsPoint(index);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getInputCount() noexcept override {
        calls.emplace_back("getInputCount");
        if (answers.getInputCount) {
            return answers.getInputCount();
        }
        return {};
    }

    [[nodiscard]] haylen::xr::SessionClient::InputSource getInputSource(std::uint32_t index) override {
        calls.emplace_back("getInputSource");
        if (answers.getInputSource) {
            return answers.getInputSource(index);
        }
        return {};
    }

    [[nodiscard]] std::string_view getInputProfile(std::uint32_t index) override {
        calls.emplace_back("getInputProfile");
        if (answers.getInputProfile) {
            return answers.getInputProfile(index);
        }
        return {};
    }

    void pulse(std::uint64_t input, float strength, float seconds) override {
        calls.emplace_back("pulse");
        if (answers.pulse) {
            answers.pulse(input, strength, seconds);
        }
    }

    void requestModels(std::span<const HaylenString> extensions) override {
        calls.emplace_back("requestModels");
        if (answers.requestModels) {
            answers.requestModels(extensions);
        }
    }

    [[nodiscard]] std::uint32_t getModelCount() noexcept override {
        calls.emplace_back("getModelCount");
        if (answers.getModelCount) {
            return answers.getModelCount();
        }
        return {};
    }

    [[nodiscard]] haylen::xr::SessionClient::Model getModel(std::uint32_t index) override {
        calls.emplace_back("getModel");
        if (answers.getModel) {
            return answers.getModel(index);
        }
        return {};
    }

    [[nodiscard]] std::span<const std::byte> getModelData(std::uint64_t model) override {
        calls.emplace_back("getModelData");
        if (answers.getModelData) {
            return answers.getModelData(model);
        }
        return {};
    }

    [[nodiscard]] std::string_view getModelNodeName(std::uint64_t model, std::uint32_t node) override {
        calls.emplace_back("getModelNodeName");
        if (answers.getModelNodeName) {
            return answers.getModelNodeName(model, node);
        }
        return {};
    }

    [[nodiscard]] haylen::xr::SessionClient::ModelNode getModelNode(std::uint64_t model, std::uint32_t node) override {
        calls.emplace_back("getModelNode");
        if (answers.getModelNode) {
            return answers.getModelNode(model, node);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getActionCount() noexcept override {
        calls.emplace_back("getActionCount");
        if (answers.getActionCount) {
            return answers.getActionCount();
        }
        return {};
    }

    [[nodiscard]] std::string_view getActionName(std::uint32_t index) override {
        calls.emplace_back("getActionName");
        if (answers.getActionName) {
            return answers.getActionName(index);
        }
        return {};
    }

    [[nodiscard]] haylen::xr::SessionClient::ActionState getActionState(std::uint32_t index) override {
        calls.emplace_back("getActionState");
        if (answers.getActionState) {
            return answers.getActionState(index);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getFeatureCount() noexcept override {
        calls.emplace_back("getFeatureCount");
        if (answers.getFeatureCount) {
            return answers.getFeatureCount();
        }
        return {};
    }

    [[nodiscard]] std::string_view getFeature(std::uint32_t index) override {
        calls.emplace_back("getFeature");
        if (answers.getFeature) {
            return answers.getFeature(index);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getBlendModeCount() noexcept override {
        calls.emplace_back("getBlendModeCount");
        if (answers.getBlendModeCount) {
            return answers.getBlendModeCount();
        }
        return {};
    }

    [[nodiscard]] haylen::xr::SessionClient::BlendMode getOfferedBlendMode(std::uint32_t index) override {
        calls.emplace_back("getOfferedBlendMode");
        if (answers.getOfferedBlendMode) {
            return answers.getOfferedBlendMode(index);
        }
        return {};
    }

    [[nodiscard]] haylen::xr::SessionClient::BlendMode getBlendMode() noexcept override {
        calls.emplace_back("getBlendMode");
        if (answers.getBlendMode) {
            return answers.getBlendMode();
        }
        return {};
    }

    void setBlendMode(haylen::xr::SessionClient::BlendMode mode) override {
        calls.emplace_back("setBlendMode");
        if (answers.setBlendMode) {
            answers.setBlendMode(mode);
        }
    }

    [[nodiscard]] std::uint64_t addAnchor(const haylen::xr::SessionClient::Pose& pose) override {
        calls.emplace_back("addAnchor");
        if (answers.addAnchor) {
            return answers.addAnchor(pose);
        }
        return {};
    }

    void removeAnchor(std::uint64_t anchor) override {
        calls.emplace_back("removeAnchor");
        if (answers.removeAnchor) {
            answers.removeAnchor(anchor);
        }
    }

    [[nodiscard]] std::uint64_t addHitTest(const haylen::xr::SessionClient::HitTest& test) override {
        calls.emplace_back("addHitTest");
        if (answers.addHitTest) {
            return answers.addHitTest(test);
        }
        return {};
    }

    void removeHitTest(std::uint64_t test) override {
        calls.emplace_back("removeHitTest");
        if (answers.removeHitTest) {
            answers.removeHitTest(test);
        }
    }

    [[nodiscard]] std::uint64_t getNative(std::string_view name) override {
        calls.emplace_back("getNative");
        if (answers.getNative) {
            return answers.getNative(name);
        }
        return {};
    }

    void endFrame() override {
        calls.emplace_back("endFrame");
        if (answers.endFrame) {
            answers.endFrame();
        }
    }

    [[nodiscard]] std::uint32_t getFrameRateCount() noexcept override {
        calls.emplace_back("getFrameRateCount");
        if (answers.getFrameRateCount) {
            return answers.getFrameRateCount();
        }
        return {};
    }

    [[nodiscard]] float getOfferedFrameRate(std::uint32_t index) override {
        calls.emplace_back("getOfferedFrameRate");
        if (answers.getOfferedFrameRate) {
            return answers.getOfferedFrameRate(index);
        }
        return {};
    }

    [[nodiscard]] float getFrameRate() noexcept override {
        calls.emplace_back("getFrameRate");
        if (answers.getFrameRate) {
            return answers.getFrameRate();
        }
        return {};
    }

    void requestFrameRate(float rate) override {
        calls.emplace_back("requestFrameRate");
        if (answers.requestFrameRate) {
            answers.requestFrameRate(rate);
        }
    }

    void requestViewScale(float scale) override {
        calls.emplace_back("requestViewScale");
        if (answers.requestViewScale) {
            answers.requestViewScale(scale);
        }
    }

    [[nodiscard]] float getFoveation() noexcept override {
        calls.emplace_back("getFoveation");
        if (answers.getFoveation) {
            return answers.getFoveation();
        }
        return {};
    }

    void setFoveation(float level) override {
        calls.emplace_back("setFoveation");
        if (answers.setFoveation) {
            answers.setFoveation(level);
        }
    }

    void setDepthRange(float nearPlane, float farPlane) noexcept override {
        calls.emplace_back("setDepthRange");
        if (answers.setDepthRange) {
            answers.setDepthRange(nearPlane, farPlane);
        }
    }

    void close() noexcept override {
        calls.emplace_back("close");
        if (answers.close) {
            answers.close();
        }
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
