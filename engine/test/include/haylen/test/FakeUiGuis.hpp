// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `7b766108c9077790d23dd03ecfcb98cb79f02f8d1861ccf9401974afa990b48e`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/ui/GuisProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ui.Guis`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiGuis final : public haylen::ui::GuisProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(const haylen::core::Variant& tree, const haylen::ui::GuisClient::Mount& options)> mount;
        std::function<void(HaylenHandle gui)> unmount;
        std::function<void(HaylenHandle gui, std::string_view node, const haylen::core::Variant& properties)> set;
        std::function<haylen::core::Variant(HaylenHandle gui, std::string_view node, std::string_view property)> get;
        std::function<void(HaylenHandle gui, std::string_view node, const haylen::core::Variant& children)> replaceChildren;
        std::function<void(HaylenHandle gui, std::string_view node, std::string_view name, const haylen::core::Variant& arguments)> command;
        std::function<void(HaylenHandle gui)> show;
        std::function<void(HaylenHandle gui)> hide;
        std::function<bool(HaylenHandle gui)> isVisible;
        std::function<void(HaylenHandle gui, haylen::ui::GuiAnchorClient anchor)> setAnchor;
        std::function<void(HaylenHandle gui)> clearAnchor;
        std::function<HaylenHandle(HaylenHandle gui, std::string_view node, std::string_view event, HaylenCallback listener, HaylenOwner owner)> listen;
        std::function<void(HaylenHandle listener)> removeListener;
        std::function<haylen::math::Rect2D(HaylenHandle gui, std::string_view node)> getBounds;
        std::function<std::uint32_t()> getCount;
        std::function<HaylenHandle(HaylenCallback listener, HaylenOwner owner)> listenAll;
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

    [[nodiscard]] const haylen::core::Variant& get(HaylenHandle gui, std::string_view node, std::string_view property) override {
        calls.emplace_back("get");
        getResult = answers.get ? answers.get(gui, node, property) : haylen::core::Variant();
        return getResult;
    }

    void replaceChildren(HaylenHandle gui, std::string_view node, const haylen::core::Variant& children) override {
        calls.emplace_back("replaceChildren");
        if (answers.replaceChildren) {
            answers.replaceChildren(gui, node, children);
        }
    }

    void command(HaylenHandle gui, std::string_view node, std::string_view name, const haylen::core::Variant& arguments) override {
        calls.emplace_back("command");
        if (answers.command) {
            answers.command(gui, node, name, arguments);
        }
    }

    void show(HaylenHandle gui) override {
        calls.emplace_back("show");
        if (answers.show) {
            answers.show(gui);
        }
    }

    void hide(HaylenHandle gui) override {
        calls.emplace_back("hide");
        if (answers.hide) {
            answers.hide(gui);
        }
    }

    [[nodiscard]] bool isVisible(HaylenHandle gui) override {
        calls.emplace_back("isVisible");
        if (answers.isVisible) {
            return answers.isVisible(gui);
        }
        return {};
    }

    void setAnchor(HaylenHandle gui, haylen::ui::GuiAnchorClient anchor) override {
        calls.emplace_back("setAnchor");
        if (answers.setAnchor) {
            answers.setAnchor(gui, anchor);
        }
    }

    void clearAnchor(HaylenHandle gui) override {
        calls.emplace_back("clearAnchor");
        if (answers.clearAnchor) {
            answers.clearAnchor(gui);
        }
    }

    HaylenHandle listen(HaylenHandle gui, std::string_view node, std::string_view event, HaylenCallback listener, HaylenOwner owner) override {
        calls.emplace_back("listen");
        if (answers.listen) {
            return answers.listen(gui, node, event, listener, owner);
        }
        haylen::core::ContractCallback(listener).release();
        return {};
    }

    void removeListener(HaylenHandle listener) override {
        calls.emplace_back("removeListener");
        if (answers.removeListener) {
            answers.removeListener(listener);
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

    [[nodiscard]] HaylenHandle listenAll(HaylenCallback listener, HaylenOwner owner) override {
        calls.emplace_back("listenAll");
        if (answers.listenAll) {
            return answers.listenAll(listener, owner);
        }
        return haylen::ui::GuisProvider::listenAll(listener, owner);
    }

  private:
    haylen::core::Variant getResult;
};

} // namespace haylen::test
