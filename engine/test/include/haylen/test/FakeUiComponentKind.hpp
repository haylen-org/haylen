// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `5f20503a9e40f85557981fe71e1eb707f0e1a652c4417c41aa344485d8e8ae5f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/ComponentKindProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.ui.ComponentKind`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiComponentKind final : public haylen::ui::ComponentKindProvider {
  public:
    struct Answers {
        std::function<HaylenInstance(const haylen::ui::ComponentKindClient::Node& options)> create;
        std::function<void(HaylenInstance node)> destroy;
        std::function<haylen::math::Vec2(HaylenInstance node, haylen::math::Vec2 available, haylen::ui::ComponentChildrenClient children)> measure;
        std::function<void(HaylenInstance node, haylen::math::Rect2D bounds, haylen::ui::ComponentChildrenClient children)> arrange;
        std::function<void(HaylenInstance node, haylen::ui::PainterClient painter, haylen::math::Rect2D bounds)> paint;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenInstance create(const haylen::ui::ComponentKindClient::Node& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(options);
        }
        return {};
    }

    void destroy(HaylenInstance node) noexcept override {
        calls.emplace_back("destroy");
        if (answers.destroy) {
            answers.destroy(node);
            return;
        }
        haylen::ui::ComponentKindProvider::destroy(node);
    }

    [[nodiscard]] haylen::math::Vec2 measure(HaylenInstance node, haylen::math::Vec2 available, haylen::ui::ComponentChildrenClient children) override {
        calls.emplace_back("measure");
        if (answers.measure) {
            return answers.measure(node, available, children);
        }
        return haylen::ui::ComponentKindProvider::measure(node, available, children);
    }

    void arrange(HaylenInstance node, haylen::math::Rect2D bounds, haylen::ui::ComponentChildrenClient children) override {
        calls.emplace_back("arrange");
        if (answers.arrange) {
            answers.arrange(node, bounds, children);
            return;
        }
        haylen::ui::ComponentKindProvider::arrange(node, bounds, children);
    }

    void paint(HaylenInstance node, haylen::ui::PainterClient painter, haylen::math::Rect2D bounds) override {
        calls.emplace_back("paint");
        if (answers.paint) {
            answers.paint(node, painter, bounds);
        }
    }
};

} // namespace haylen::test
