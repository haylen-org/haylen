// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `bcd169b65de0a2cf25688d03f9089f9d057fbc1f250edae29a6b485a625c2f7f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Views3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics3d.Views3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DViews3D final : public haylen::graphics3d::Views3DProvider {
  public:
    struct Answers {
        std::function<void(HaylenHandle world, HaylenHandle camera, const haylen::graphics3d::Views3DClient::Options& options)> render;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void render(HaylenHandle world, HaylenHandle camera, const haylen::graphics3d::Views3DClient::Options& options) override {
        calls.emplace_back("render");
        if (answers.render) {
            answers.render(world, camera, options);
        }
    }
};

} // namespace haylen::test
