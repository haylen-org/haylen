// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `fa1abdcaec0cdb3933a200cd31996db6b7a8e9e4ae04c1d9ade623ff07dadda9`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/WorldHelper2DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.physics2d.WorldHelper2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics2DWorldHelper2D final : public haylen::physics2d::WorldHelper2DProvider {
  public:
    struct Answers {
        std::function<void(HaylenSink bytes)> saveState;
        std::function<std::uint64_t(std::span<const std::byte> state)> restoreState;
        std::function<std::uint64_t(std::uint64_t hash)> hashLayout;
        std::function<std::uint64_t(std::uint64_t hash)> hashState;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void saveState(HaylenSink bytes) noexcept override {
        calls.emplace_back("saveState");
        if (answers.saveState) {
            answers.saveState(bytes);
        }
    }

    [[nodiscard]] std::uint64_t restoreState(std::span<const std::byte> state) override {
        calls.emplace_back("restoreState");
        if (answers.restoreState) {
            return answers.restoreState(state);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t hashLayout(std::uint64_t hash) noexcept override {
        calls.emplace_back("hashLayout");
        if (answers.hashLayout) {
            return answers.hashLayout(hash);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t hashState(std::uint64_t hash) noexcept override {
        calls.emplace_back("hashState");
        if (answers.hashState) {
            return answers.hashState(hash);
        }
        return {};
    }
};

} // namespace haylen::test
