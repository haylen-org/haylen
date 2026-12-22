// The command "haylen engine contract" generates this file from `engine/contract/procedural2d.json`, and the digest of the rest of the file is `345be2d58c09cb7207d8847246b9464b35ef5f884d87559797f3ebe372712f52`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/procedural/Generators2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.procedural2d.Generators2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeProcedural2DGenerators2D final : public haylen::procedural2d::Generators2DProvider {
  public:
    struct Answers {
        std::function<haylen::procedural2d::Generators2DClient::Grid(const haylen::procedural2d::Generators2DClient::CaveOptions& options)> generateCave;
        std::function<haylen::procedural2d::Generators2DClient::Grid(const haylen::procedural2d::Generators2DClient::WalkOptions& options)> generateWalk;
        std::function<haylen::procedural2d::Generators2DClient::Grid(HaylenSink rooms, const haylen::procedural2d::Generators2DClient::DungeonOptions& options)> generateDungeon;
        std::function<haylen::procedural2d::Generators2DClient::Grid(const haylen::procedural2d::Generators2DClient::MazeOptions& options)> generateMaze;
        std::function<haylen::procedural2d::Generators2DClient::Grid(const haylen::procedural2d::Generators2DClient::Grid& sample, const haylen::procedural2d::Generators2DClient::CollapseOptions& options)> collapse;
        std::function<haylen::procedural2d::Generators2DClient::Grid(const haylen::procedural2d::Generators2DClient::Grid& terrain, const haylen::procedural2d::Generators2DClient::AutotileOptions& options)> autotile;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::procedural2d::Generators2DClient::Grid generateCave(const haylen::procedural2d::Generators2DClient::CaveOptions& options) override {
        calls.emplace_back("generateCave");
        if (answers.generateCave) {
            return answers.generateCave(options);
        }
        return {};
    }

    [[nodiscard]] haylen::procedural2d::Generators2DClient::Grid generateWalk(const haylen::procedural2d::Generators2DClient::WalkOptions& options) override {
        calls.emplace_back("generateWalk");
        if (answers.generateWalk) {
            return answers.generateWalk(options);
        }
        return {};
    }

    [[nodiscard]] haylen::procedural2d::Generators2DClient::Grid generateDungeon(HaylenSink rooms, const haylen::procedural2d::Generators2DClient::DungeonOptions& options) override {
        calls.emplace_back("generateDungeon");
        if (answers.generateDungeon) {
            return answers.generateDungeon(rooms, options);
        }
        return {};
    }

    [[nodiscard]] haylen::procedural2d::Generators2DClient::Grid generateMaze(const haylen::procedural2d::Generators2DClient::MazeOptions& options) override {
        calls.emplace_back("generateMaze");
        if (answers.generateMaze) {
            return answers.generateMaze(options);
        }
        return {};
    }

    [[nodiscard]] haylen::procedural2d::Generators2DClient::Grid collapse(const haylen::procedural2d::Generators2DClient::Grid& sample, const haylen::procedural2d::Generators2DClient::CollapseOptions& options) override {
        calls.emplace_back("collapse");
        if (answers.collapse) {
            return answers.collapse(sample, options);
        }
        return {};
    }

    [[nodiscard]] haylen::procedural2d::Generators2DClient::Grid autotile(const haylen::procedural2d::Generators2DClient::Grid& terrain, const haylen::procedural2d::Generators2DClient::AutotileOptions& options) override {
        calls.emplace_back("autotile");
        if (answers.autotile) {
            return answers.autotile(terrain, options);
        }
        return {};
    }
};

} // namespace haylen::test
