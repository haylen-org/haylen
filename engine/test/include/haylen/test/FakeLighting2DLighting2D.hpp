// The command "haylen engine contract" generates this file from `engine/contract/lighting2d.json`, and the digest of the rest of the file is `056d61078f312a1fc9311544eabe16b33ad9bfd0f5e31dd328c3adf69bea9c83`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/lighting/Lighting2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.lighting2d.Lighting2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeLighting2DLighting2D final : public haylen::lighting2d::Lighting2DProvider {
  public:
    struct Answers {
        std::function<haylen::math::Color(std::uint64_t tree, haylen::math::Vec2 point, const haylen::lighting2d::Lighting2DClient::Query& query)> illuminate;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::math::Color illuminate(std::uint64_t tree, haylen::math::Vec2 point, const haylen::lighting2d::Lighting2DClient::Query& query) override {
        calls.emplace_back("illuminate");
        if (answers.illuminate) {
            return answers.illuminate(tree, point, query);
        }
        return {};
    }
};

} // namespace haylen::test
