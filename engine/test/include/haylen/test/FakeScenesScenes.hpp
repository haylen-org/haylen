// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `5868bdc9b37a7abf830447b4a546c0624f19c452ee0dac8f1c7735b6d8f50f7b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/scenes/ScenesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.scenes.Scenes`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeScenesScenes final : public haylen::scenes::ScenesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view type, const haylen::scenes::ScenesClient::Change& options)> push;
        std::function<HaylenHandle(std::string_view type, const haylen::scenes::ScenesClient::Change& options)> replace;
        std::function<void(HaylenHandle scene)> completeLoad;
        std::function<void(HaylenHandle scene, std::string_view message)> failLoad;
        std::function<void(HaylenHandle scene, float value, std::string_view message)> setLoadProgress;
        std::function<void(const haylen::scenes::ScenesClient::Change& options)> pop;
        std::function<HaylenOwner(HaylenHandle scene)> getOwner;
        std::function<std::uint64_t(HaylenHandle scene, std::uint32_t dimension)> getTree;
        std::function<std::uint32_t()> getDepth;
        std::function<bool()> isTransitioning;
        std::function<void(haylen::scenes::SceneClient scene, const haylen::scenes::ScenesClient::Change& options)> pushScene;
        std::function<void(haylen::scenes::SceneClient scene, const haylen::scenes::ScenesClient::Change& options)> replaceScene;
        std::function<haylen::scenes::SceneClient(std::string_view type)> makeScene;
        std::function<haylen::scenes::SceneClient(HaylenHandle scene)> lendScene;
        std::function<haylen::scenes::ScenesClient::Description(haylen::scenes::SceneClient scene)> describe;
        std::function<void(std::uint32_t level, const haylen::scenes::ScenesClient::Change& options)> popTo;
        std::function<void(haylen::scenes::SceneClient scene, const haylen::scenes::ScenesClient::Change& options)> preload;
        std::function<void(haylen::scenes::SceneClient scene)> cancelPreload;
        std::function<bool(haylen::scenes::SceneClient scene)> isPreloaded;
        std::function<void()> clear;
        std::function<haylen::scenes::SceneClient(std::uint32_t index)> getScene;
        std::function<float()> getLoadingViewOpacity;
        std::function<haylen::scenes::TransitionClient(std::string_view name, const haylen::scenes::ScenesClient::EffectOptions& options)> makeEffect;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle push(std::string_view type, const haylen::scenes::ScenesClient::Change& options) override {
        calls.emplace_back("push");
        if (answers.push) {
            return answers.push(type, options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle replace(std::string_view type, const haylen::scenes::ScenesClient::Change& options) override {
        calls.emplace_back("replace");
        if (answers.replace) {
            return answers.replace(type, options);
        }
        return {};
    }

    void completeLoad(HaylenHandle scene) override {
        calls.emplace_back("completeLoad");
        if (answers.completeLoad) {
            answers.completeLoad(scene);
        }
    }

    void failLoad(HaylenHandle scene, std::string_view message) override {
        calls.emplace_back("failLoad");
        if (answers.failLoad) {
            answers.failLoad(scene, message);
        }
    }

    void setLoadProgress(HaylenHandle scene, float value, std::string_view message) override {
        calls.emplace_back("setLoadProgress");
        if (answers.setLoadProgress) {
            answers.setLoadProgress(scene, value, message);
        }
    }

    void pop(const haylen::scenes::ScenesClient::Change& options) override {
        calls.emplace_back("pop");
        if (answers.pop) {
            answers.pop(options);
        }
    }

    [[nodiscard]] HaylenOwner getOwner(HaylenHandle scene) override {
        calls.emplace_back("getOwner");
        if (answers.getOwner) {
            return answers.getOwner(scene);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getTree(HaylenHandle scene, std::uint32_t dimension) override {
        calls.emplace_back("getTree");
        if (answers.getTree) {
            return answers.getTree(scene, dimension);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getDepth() noexcept override {
        calls.emplace_back("getDepth");
        if (answers.getDepth) {
            return answers.getDepth();
        }
        return {};
    }

    [[nodiscard]] bool isTransitioning() noexcept override {
        calls.emplace_back("isTransitioning");
        if (answers.isTransitioning) {
            return answers.isTransitioning();
        }
        return {};
    }

    void pushScene(haylen::scenes::SceneClient scene, const haylen::scenes::ScenesClient::Change& options) override {
        calls.emplace_back("pushScene");
        if (answers.pushScene) {
            answers.pushScene(scene, options);
        }
    }

    void replaceScene(haylen::scenes::SceneClient scene, const haylen::scenes::ScenesClient::Change& options) override {
        calls.emplace_back("replaceScene");
        if (answers.replaceScene) {
            answers.replaceScene(scene, options);
        }
    }

    [[nodiscard]] haylen::scenes::SceneClient makeScene(std::string_view type) override {
        calls.emplace_back("makeScene");
        if (answers.makeScene) {
            return answers.makeScene(type);
        }
        return {};
    }

    [[nodiscard]] haylen::scenes::SceneClient lendScene(HaylenHandle scene) override {
        calls.emplace_back("lendScene");
        if (answers.lendScene) {
            return answers.lendScene(scene);
        }
        return {};
    }

    [[nodiscard]] haylen::scenes::ScenesClient::Description describe(haylen::scenes::SceneClient scene) override {
        calls.emplace_back("describe");
        if (answers.describe) {
            return answers.describe(scene);
        }
        return {};
    }

    void popTo(std::uint32_t level, const haylen::scenes::ScenesClient::Change& options) override {
        calls.emplace_back("popTo");
        if (answers.popTo) {
            answers.popTo(level, options);
        }
    }

    void preload(haylen::scenes::SceneClient scene, const haylen::scenes::ScenesClient::Change& options) override {
        calls.emplace_back("preload");
        if (answers.preload) {
            answers.preload(scene, options);
        }
    }

    void cancelPreload(haylen::scenes::SceneClient scene) override {
        calls.emplace_back("cancelPreload");
        if (answers.cancelPreload) {
            answers.cancelPreload(scene);
        }
    }

    [[nodiscard]] bool isPreloaded(haylen::scenes::SceneClient scene) override {
        calls.emplace_back("isPreloaded");
        if (answers.isPreloaded) {
            return answers.isPreloaded(scene);
        }
        return {};
    }

    void clear() override {
        calls.emplace_back("clear");
        if (answers.clear) {
            answers.clear();
        }
    }

    [[nodiscard]] haylen::scenes::SceneClient getScene(std::uint32_t index) override {
        calls.emplace_back("getScene");
        if (answers.getScene) {
            return answers.getScene(index);
        }
        return {};
    }

    [[nodiscard]] float getLoadingViewOpacity() noexcept override {
        calls.emplace_back("getLoadingViewOpacity");
        if (answers.getLoadingViewOpacity) {
            return answers.getLoadingViewOpacity();
        }
        return {};
    }

    [[nodiscard]] haylen::scenes::TransitionClient makeEffect(std::string_view name, const haylen::scenes::ScenesClient::EffectOptions& options) override {
        calls.emplace_back("makeEffect");
        if (answers.makeEffect) {
            return answers.makeEffect(name, options);
        }
        return {};
    }
};

} // namespace haylen::test
