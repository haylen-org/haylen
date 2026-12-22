// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `4c001539e936d5b491d46000711329134bbc5783b82b12e667af803c55c6f227`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/navigation/Backend2DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.navigation2d.Backend2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNavigation2DBackend2D final : public haylen::navigation2d::Backend2DProvider {
  public:
    struct Answers {
        std::function<std::string_view()> getName;
        std::function<haylen::navigation2d::NavMesh2DClient(const haylen::navigation2d::Geometry2D& geometry, const haylen::navigation2d::BakeSettings2D& settings)> bake;
        std::function<haylen::navigation2d::NavMesh2DClient(std::span<const std::byte> bytes, std::string_view file)> decode;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view getName() noexcept override {
        calls.emplace_back("getName");
        if (answers.getName) {
            return answers.getName();
        }
        return {};
    }

    [[nodiscard]] haylen::navigation2d::NavMesh2DClient bake(const haylen::navigation2d::Geometry2D& geometry, const haylen::navigation2d::BakeSettings2D& settings) override {
        calls.emplace_back("bake");
        if (answers.bake) {
            return answers.bake(geometry, settings);
        }
        return {};
    }

    [[nodiscard]] haylen::navigation2d::NavMesh2DClient decode(std::span<const std::byte> bytes, std::string_view file) override {
        calls.emplace_back("decode");
        if (answers.decode) {
            return answers.decode(bytes, file);
        }
        return {};
    }
};

} // namespace haylen::test
