// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `7cc056f1ccef99696ea4328e48e7c1d00bcd78bfe326d473e0f0f3d501b43674`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/Timelines3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.animation3d.Timelines3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimation3DTimelines3D final : public haylen::animation3d::Timelines3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::animation3d::Timelines3DClient::Options& options)> create;
        std::function<void(HaylenHandle timeline, const haylen::animation3d::Timelines3DClient::Options& options)> replace;
        std::function<haylen::animation3d::Timelines3DClient::Info(HaylenHandle timeline)> getInfo;
        std::function<void(HaylenHandle timeline, HaylenSink clips)> getClips;
        std::function<void(HaylenHandle timeline, HaylenSink cameras)> getCameras;
        std::function<void(HaylenHandle timeline, HaylenSink sounds)> getSounds;
        std::function<void(HaylenHandle timeline, HaylenSink events)> getEvents;
        std::function<void(HaylenHandle timeline, HaylenSink properties)> getProperties;
        std::function<void(HaylenHandle timeline, std::uint32_t property, HaylenSink keys)> getKeys;
        std::function<HaylenInstance(HaylenHandle timeline)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle timeline)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::animation3d::Timelines3DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void replace(HaylenHandle timeline, const haylen::animation3d::Timelines3DClient::Options& options) override {
        calls.emplace_back("replace");
        if (answers.replace) {
            answers.replace(timeline, options);
        }
    }

    [[nodiscard]] haylen::animation3d::Timelines3DClient::Info getInfo(HaylenHandle timeline) override {
        calls.emplace_back("getInfo");
        if (answers.getInfo) {
            return answers.getInfo(timeline);
        }
        return {};
    }

    void getClips(HaylenHandle timeline, HaylenSink clips) override {
        calls.emplace_back("getClips");
        if (answers.getClips) {
            answers.getClips(timeline, clips);
        }
    }

    void getCameras(HaylenHandle timeline, HaylenSink cameras) override {
        calls.emplace_back("getCameras");
        if (answers.getCameras) {
            answers.getCameras(timeline, cameras);
        }
    }

    void getSounds(HaylenHandle timeline, HaylenSink sounds) override {
        calls.emplace_back("getSounds");
        if (answers.getSounds) {
            answers.getSounds(timeline, sounds);
        }
    }

    void getEvents(HaylenHandle timeline, HaylenSink events) override {
        calls.emplace_back("getEvents");
        if (answers.getEvents) {
            answers.getEvents(timeline, events);
        }
    }

    void getProperties(HaylenHandle timeline, HaylenSink properties) override {
        calls.emplace_back("getProperties");
        if (answers.getProperties) {
            answers.getProperties(timeline, properties);
        }
    }

    void getKeys(HaylenHandle timeline, std::uint32_t property, HaylenSink keys) override {
        calls.emplace_back("getKeys");
        if (answers.getKeys) {
            answers.getKeys(timeline, property, keys);
        }
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle timeline) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(timeline);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance, owner);
        }
        return {};
    }

    void release(HaylenHandle timeline) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(timeline);
        }
    }
};

} // namespace haylen::test
