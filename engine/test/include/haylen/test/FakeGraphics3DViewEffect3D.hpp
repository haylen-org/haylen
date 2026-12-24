// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `ada34971795ab11386080bdaf9b8595039f2eafff2b4fa53a096b3b349354d53`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/ViewEffect3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.graphics3d.ViewEffect3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DViewEffect3D final : public haylen::graphics3d::ViewEffect3DProvider {
  public:
    struct Answers {
        std::function<haylen::graphics3d::ViewEffect3DClient::Support(haylen::graphics3d::ViewEffect3DClient::Tier tier)> getSupport;
        std::function<haylen::graphics3d::ViewEffect3DClient::Needs(haylen::graphics3d::ViewEffect3DClient::Tier tier)> getNeeds;
        std::function<haylen::graphics3d::ViewEffect3DClient::Outputs(haylen::graphics3d::ViewEffect3DClient::Tier tier)> getOutputs;
        std::function<bool(const haylen::graphics3d::ViewEffect3DClient::Frame& frame)> render;
        std::function<void(std::uint32_t reach, HaylenSink changes)> listTileChanges;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::graphics3d::ViewEffect3DClient::Support getSupport(haylen::graphics3d::ViewEffect3DClient::Tier tier) override {
        calls.emplace_back("getSupport");
        if (answers.getSupport) {
            return answers.getSupport(tier);
        }
        return {};
    }

    [[nodiscard]] haylen::graphics3d::ViewEffect3DClient::Needs getNeeds(haylen::graphics3d::ViewEffect3DClient::Tier tier) override {
        calls.emplace_back("getNeeds");
        if (answers.getNeeds) {
            return answers.getNeeds(tier);
        }
        return {};
    }

    [[nodiscard]] haylen::graphics3d::ViewEffect3DClient::Outputs getOutputs(haylen::graphics3d::ViewEffect3DClient::Tier tier) override {
        calls.emplace_back("getOutputs");
        if (answers.getOutputs) {
            return answers.getOutputs(tier);
        }
        return {};
    }

    [[nodiscard]] bool render(const haylen::graphics3d::ViewEffect3DClient::Frame& frame) override {
        calls.emplace_back("render");
        if (answers.render) {
            return answers.render(frame);
        }
        return {};
    }

    void listTileChanges(std::uint32_t reach, HaylenSink changes) override {
        calls.emplace_back("listTileChanges");
        if (answers.listTileChanges) {
            answers.listTileChanges(reach, changes);
        }
    }
};

} // namespace haylen::test
