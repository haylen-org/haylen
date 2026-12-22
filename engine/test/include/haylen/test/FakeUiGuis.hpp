// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `50bfd7fc2db4183f8b35b2055ebf6be54cfaaa17b5fe9f74cc40ebbad3b50629`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/GuisProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ui.Guis`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiGuis final : public haylen::ui::GuisProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(const haylen::core::Variant& tree, const haylen::ui::GuisClient::Mount& options)> mount;
        std::function<void(HaylenHandle gui)> unmount;
        std::function<void(HaylenHandle gui, std::string_view node, const haylen::core::Variant& properties)> set;
        std::function<haylen::math::Rect2D(HaylenHandle gui, std::string_view node)> getBounds;
        std::function<std::uint32_t()> getCount;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle mount(const haylen::core::Variant& tree, const haylen::ui::GuisClient::Mount& options) override {
        calls.emplace_back("mount");
        if (answers.mount) {
            return answers.mount(tree, options);
        }
        return {};
    }

    void unmount(HaylenHandle gui) override {
        calls.emplace_back("unmount");
        if (answers.unmount) {
            answers.unmount(gui);
        }
    }

    void set(HaylenHandle gui, std::string_view node, const haylen::core::Variant& properties) override {
        calls.emplace_back("set");
        if (answers.set) {
            answers.set(gui, node, properties);
        }
    }

    [[nodiscard]] haylen::math::Rect2D getBounds(HaylenHandle gui, std::string_view node) override {
        calls.emplace_back("getBounds");
        if (answers.getBounds) {
            return answers.getBounds(gui, node);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getCount() noexcept override {
        calls.emplace_back("getCount");
        if (answers.getCount) {
            return answers.getCount();
        }
        return {};
    }
};

} // namespace haylen::test
