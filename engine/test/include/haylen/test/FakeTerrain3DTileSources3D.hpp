// The command "haylen engine contract" generates this file from `engine/contract/terrain3d.json`, and the digest of the rest of the file is `59f1687cafe778fde20e8fdb5689334e33033bdf707ecc290e1925136f7f1ea8`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/terrain/TileSources3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.terrain3d.TileSources3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTerrain3DTileSources3D final : public haylen::terrain3d::TileSources3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::terrain3d::TileSource3DClient source, HaylenOwner owner)> add;
        std::function<void(HaylenHandle source)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::terrain3d::TileSource3DClient source, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, source, owner);
        }
        return {};
    }

    void remove(HaylenHandle source) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(source);
        }
    }
};

} // namespace haylen::test
