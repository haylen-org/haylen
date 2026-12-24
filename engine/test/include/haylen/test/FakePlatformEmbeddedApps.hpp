// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `aa26edf2db9f07ddaa65030bbd6d87a196ae1129b8d07cb635bbbf9dd149dbb3`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/EmbeddedAppsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.EmbeddedApps`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformEmbeddedApps final : public haylen::platform::EmbeddedAppsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(const haylen::platform::EmbeddedAppsClient::Options& options, HaylenCallback listener, HaylenOwner owner)> open;
        std::function<void(HaylenHandle app)> start;
        std::function<void(HaylenHandle app)> stop;
        std::function<void(HaylenHandle app)> restart;
        std::function<void(HaylenHandle app)> pause;
        std::function<void(HaylenHandle app)> resume;
        std::function<void(HaylenHandle app, const haylen::platform::EmbeddedAppsClient::Surface& surface)> setSurface;
        std::function<void(HaylenHandle app)> focus;
        std::function<void(HaylenHandle app)> blur;
        std::function<void(HaylenHandle app, haylen::math::Rect2D area)> setPlacement;
        std::function<void(HaylenHandle app, const haylen::platform::EventQueueClient::Event& event)> postInput;
        std::function<void(HaylenHandle app, std::string_view name, std::string_view data)> send;
        std::function<haylen::platform::EmbeddedAppsClient::State(HaylenHandle app)> getState;
        std::function<HaylenHandle(HaylenHandle app, HaylenOwner owner)> getTexture;
        std::function<void(HaylenHandle app)> close;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle open(const haylen::platform::EmbeddedAppsClient::Options& options, HaylenCallback listener, HaylenOwner owner) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(options, listener, owner);
        }
        haylen::core::ContractCallback(listener).release();
        return {};
    }

    void start(HaylenHandle app) override {
        calls.emplace_back("start");
        if (answers.start) {
            answers.start(app);
        }
    }

    void stop(HaylenHandle app) override {
        calls.emplace_back("stop");
        if (answers.stop) {
            answers.stop(app);
        }
    }

    void restart(HaylenHandle app) override {
        calls.emplace_back("restart");
        if (answers.restart) {
            answers.restart(app);
        }
    }

    void pause(HaylenHandle app) override {
        calls.emplace_back("pause");
        if (answers.pause) {
            answers.pause(app);
        }
    }

    void resume(HaylenHandle app) override {
        calls.emplace_back("resume");
        if (answers.resume) {
            answers.resume(app);
        }
    }

    void setSurface(HaylenHandle app, const haylen::platform::EmbeddedAppsClient::Surface& surface) override {
        calls.emplace_back("setSurface");
        if (answers.setSurface) {
            answers.setSurface(app, surface);
        }
    }

    void focus(HaylenHandle app) override {
        calls.emplace_back("focus");
        if (answers.focus) {
            answers.focus(app);
        }
    }

    void blur(HaylenHandle app) override {
        calls.emplace_back("blur");
        if (answers.blur) {
            answers.blur(app);
        }
    }

    void setPlacement(HaylenHandle app, haylen::math::Rect2D area) override {
        calls.emplace_back("setPlacement");
        if (answers.setPlacement) {
            answers.setPlacement(app, area);
        }
    }

    void postInput(HaylenHandle app, const haylen::platform::EventQueueClient::Event& event) override {
        calls.emplace_back("postInput");
        if (answers.postInput) {
            answers.postInput(app, event);
        }
    }

    void send(HaylenHandle app, std::string_view name, std::string_view data) override {
        calls.emplace_back("send");
        if (answers.send) {
            answers.send(app, name, data);
        }
    }

    [[nodiscard]] haylen::platform::EmbeddedAppsClient::State getState(HaylenHandle app) override {
        calls.emplace_back("getState");
        if (answers.getState) {
            return answers.getState(app);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle getTexture(HaylenHandle app, HaylenOwner owner) override {
        calls.emplace_back("getTexture");
        if (answers.getTexture) {
            return answers.getTexture(app, owner);
        }
        return {};
    }

    void close(HaylenHandle app) override {
        calls.emplace_back("close");
        if (answers.close) {
            answers.close(app);
        }
    }
};

} // namespace haylen::test
