// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `f181e9c8aceca39e7d36f6c400e4b25c82ffb65c5c8e0d680b7f233ab3d76d97`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/particles/Emitters3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.particles3d.Emitters3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeParticles3DEmitters3D final : public haylen::particles3d::Emitters3DProvider {
  public:
    struct Answers {
        std::function<void(std::uint64_t tree, std::uint64_t node, HaylenInstance effect)> setEffect;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view emitter, std::uint32_t count)> burst;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view emitter)> start;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view emitter)> stop;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view emitter)> restart;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view emitter)> clear;
        std::function<haylen::particles3d::Emitters3DClient::Facts(std::uint64_t tree, std::uint64_t node, std::string_view emitter)> getFacts;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void setEffect(std::uint64_t tree, std::uint64_t node, HaylenInstance effect) override {
        calls.emplace_back("setEffect");
        if (answers.setEffect) {
            answers.setEffect(tree, node, effect);
        }
    }

    void burst(std::uint64_t tree, std::uint64_t node, std::string_view emitter, std::uint32_t count) override {
        calls.emplace_back("burst");
        if (answers.burst) {
            answers.burst(tree, node, emitter, count);
        }
    }

    void start(std::uint64_t tree, std::uint64_t node, std::string_view emitter) override {
        calls.emplace_back("start");
        if (answers.start) {
            answers.start(tree, node, emitter);
        }
    }

    void stop(std::uint64_t tree, std::uint64_t node, std::string_view emitter) override {
        calls.emplace_back("stop");
        if (answers.stop) {
            answers.stop(tree, node, emitter);
        }
    }

    void restart(std::uint64_t tree, std::uint64_t node, std::string_view emitter) override {
        calls.emplace_back("restart");
        if (answers.restart) {
            answers.restart(tree, node, emitter);
        }
    }

    void clear(std::uint64_t tree, std::uint64_t node, std::string_view emitter) override {
        calls.emplace_back("clear");
        if (answers.clear) {
            answers.clear(tree, node, emitter);
        }
    }

    [[nodiscard]] haylen::particles3d::Emitters3DClient::Facts getFacts(std::uint64_t tree, std::uint64_t node, std::string_view emitter) override {
        calls.emplace_back("getFacts");
        if (answers.getFacts) {
            return answers.getFacts(tree, node, emitter);
        }
        return {};
    }
};

} // namespace haylen::test
