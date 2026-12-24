// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `f48e6a9099fb3481bc992a0843d106dae8b4202b7ef766c8f2ae0cb3a8ea0ac2`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/GuiPanels3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics3d.GuiPanels3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DGuiPanels3D final : public haylen::graphics3d::GuiPanels3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::uint64_t tree, std::uint64_t node, HaylenOwner owner)> getSurface;
        std::function<haylen::graphics3d::GuiPanels3DClient::Hit(std::uint64_t tree, std::uint64_t node, haylen::math::Vec3 origin, haylen::math::Vec3 direction)> findPoint;
        std::function<haylen::math::Vec3(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 point)> getWorldPoint;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle getSurface(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) override {
        calls.emplace_back("getSurface");
        if (answers.getSurface) {
            return answers.getSurface(tree, node, owner);
        }
        return {};
    }

    [[nodiscard]] haylen::graphics3d::GuiPanels3DClient::Hit findPoint(std::uint64_t tree, std::uint64_t node, haylen::math::Vec3 origin, haylen::math::Vec3 direction) override {
        calls.emplace_back("findPoint");
        if (answers.findPoint) {
            return answers.findPoint(tree, node, origin, direction);
        }
        return {};
    }

    [[nodiscard]] haylen::math::Vec3 getWorldPoint(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 point) override {
        calls.emplace_back("getWorldPoint");
        if (answers.getWorldPoint) {
            return answers.getWorldPoint(tree, node, point);
        }
        return {};
    }
};

} // namespace haylen::test
