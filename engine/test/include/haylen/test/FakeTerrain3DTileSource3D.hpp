// The command "haylen engine contract" generates this file from `engine/contract/terrain3d.json`, and the digest of the rest of the file is `a502bb7b87b98d00e608759bbcb794e7e09079d08bea47218eb675f2f327553e`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/terrain/TileSource3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.terrain3d.TileSource3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTerrain3DTileSource3D final : public haylen::terrain3d::TileSource3DProvider {
  public:
    struct Answers {
        std::function<void(std::int32_t column, std::int32_t row, const haylen::terrain3d::Terrains3DClient::Options& tile, const haylen::terrain3d::Terrains3DClient::Samples& samples)> fill;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void fill(std::int32_t column, std::int32_t row, const haylen::terrain3d::Terrains3DClient::Options& tile, const haylen::terrain3d::Terrains3DClient::Samples& samples) override {
        calls.emplace_back("fill");
        if (answers.fill) {
            answers.fill(column, row, tile, samples);
        }
    }
};

} // namespace haylen::test
