// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `3021962f5670026d471cb449c4e83b26a8da53b17f4199d5180cd9f51dcee9e6`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/nodes/WorldsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.nodes.Worlds`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNodesWorlds final : public haylen::nodes::WorldsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::nodes::WorldsClient::Options& options)> create;
        std::function<void(HaylenHandle world)> release;
        std::function<std::uint64_t(HaylenHandle world, std::uint32_t dimension)> getTree;
        std::function<void(HaylenHandle world)> pause;
        std::function<void(HaylenHandle world)> resume;
        std::function<bool(HaylenHandle world)> isPaused;
        std::function<HaylenInstance(HaylenHandle world)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::nodes::WorldsClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void release(HaylenHandle world) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(world);
        }
    }

    [[nodiscard]] std::uint64_t getTree(HaylenHandle world, std::uint32_t dimension) override {
        calls.emplace_back("getTree");
        if (answers.getTree) {
            return answers.getTree(world, dimension);
        }
        return {};
    }

    void pause(HaylenHandle world) override {
        calls.emplace_back("pause");
        if (answers.pause) {
            answers.pause(world);
        }
    }

    void resume(HaylenHandle world) override {
        calls.emplace_back("resume");
        if (answers.resume) {
            answers.resume(world);
        }
    }

    [[nodiscard]] bool isPaused(HaylenHandle world) override {
        calls.emplace_back("isPaused");
        if (answers.isPaused) {
            return answers.isPaused(world);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(world);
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
};

} // namespace haylen::test
