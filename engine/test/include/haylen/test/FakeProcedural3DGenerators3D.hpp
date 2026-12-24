// The command "haylen engine contract" generates this file from `engine/contract/procedural3d.json`, and the digest of the rest of the file is `ec152b392e543aad1c79c17d04da42f898958b4c3b3e3d7bc6f7e533a6881731`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/procedural/Generators3DProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the service `haylen.procedural3d.Generators3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeProcedural3DGenerators3D final : public haylen::procedural3d::Generators3DProvider {
  public:
    struct Answers {
        std::function<void(const haylen::procedural3d::Generators3DClient::Heights& ground, const haylen::procedural3d::Generators3DClient::ErosionOptions& options, HaylenOwner owner, HaylenCallback eroded)> erode;
        std::function<void(const haylen::procedural3d::Generators3DClient::TileRules& rules, const haylen::procedural3d::Generators3DClient::CollapseOptions& options, HaylenOwner owner, HaylenCallback collapsed)> collapseTiles;
        std::function<void(const haylen::procedural3d::Generators3DClient::Heights& ground, const haylen::procedural3d::Generators3DClient::BlockOptions& options, HaylenOwner owner, HaylenCallback filled)> fillBlocks;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void erode(const haylen::procedural3d::Generators3DClient::Heights& ground, const haylen::procedural3d::Generators3DClient::ErosionOptions& options, HaylenOwner owner, HaylenCallback eroded) override {
        calls.emplace_back("erode");
        if (answers.erode) {
            answers.erode(ground, options, owner, eroded);
            return;
        }
        haylen::core::ContractCallback(eroded).release();
    }

    void collapseTiles(const haylen::procedural3d::Generators3DClient::TileRules& rules, const haylen::procedural3d::Generators3DClient::CollapseOptions& options, HaylenOwner owner, HaylenCallback collapsed) override {
        calls.emplace_back("collapseTiles");
        if (answers.collapseTiles) {
            answers.collapseTiles(rules, options, owner, collapsed);
            return;
        }
        haylen::core::ContractCallback(collapsed).release();
    }

    void fillBlocks(const haylen::procedural3d::Generators3DClient::Heights& ground, const haylen::procedural3d::Generators3DClient::BlockOptions& options, HaylenOwner owner, HaylenCallback filled) override {
        calls.emplace_back("fillBlocks");
        if (answers.fillBlocks) {
            answers.fillBlocks(ground, options, owner, filled);
            return;
        }
        haylen::core::ContractCallback(filled).release();
    }
};

} // namespace haylen::test
