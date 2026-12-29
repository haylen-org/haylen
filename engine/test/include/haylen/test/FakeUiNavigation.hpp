// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `fd76ddae515443ac55454762c26669f1bf81a84a24f07e59e29c0b8fef7c9189`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/ui/NavigationProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ui.Navigation`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiNavigation final : public haylen::ui::NavigationProvider {
  public:
    struct Answers {
        std::function<bool()> canGoBack;
        std::function<bool()> goBack;
        std::function<HaylenHandle(const haylen::core::Variant& properties, HaylenOwner owner)> showMessage;
        std::function<void(HaylenHandle message, const haylen::core::Variant& properties)> updateMessage;
        std::function<void(HaylenHandle message)> dismissMessage;
        std::function<void(HaylenHandle message, haylen::ui::NavigationClient::MessageEvent event, HaylenCallback heard, HaylenOwner owner)> listenMessage;
        std::function<HaylenHandle(const haylen::ui::NavigationClient::Stack& options)> createStack;
        std::function<void(HaylenHandle stack, haylen::ui::ScreenClient screen, const haylen::ui::NavigationClient::Transition& transition)> push;
        std::function<void(HaylenHandle stack, const haylen::ui::NavigationClient::Transition& transition)> pop;
        std::function<void(HaylenHandle stack, const haylen::ui::NavigationClient::Transition& transition)> popToRoot;
        std::function<void(HaylenHandle stack, haylen::ui::ScreenClient screen, const haylen::ui::NavigationClient::Transition& transition)> replace;
        std::function<void(haylen::ui::NavigationClient::EdgeBack value)> setEdgeBack;
        std::function<void(HaylenHandle stack)> closeStack;
        std::function<HaylenHandle(const haylen::ui::NavigationClient::Tabs& options)> createTabs;
        std::function<void(HaylenHandle tabs, std::string_view id)> selectTab;
        std::function<HaylenHandle(HaylenHandle tabs, std::string_view id)> getTabStack;
        std::function<void(HaylenHandle tabs)> closeTabs;
        std::function<HaylenHandle(const haylen::ui::NavigationClient::Split& options)> createSplit;
        std::function<void(HaylenHandle split, haylen::ui::ScreenClient screen, const haylen::ui::NavigationClient::Transition& transition)> showDetail;
        std::function<void(HaylenHandle split, const haylen::ui::NavigationClient::Transition& transition)> clearDetail;
        std::function<void(HaylenHandle split, haylen::ui::NavigationClient::SplitLayout layout)> setSplitLayout;
        std::function<HaylenHandle(HaylenHandle split)> getSplitStack;
        std::function<void(HaylenHandle split)> closeSplit;
        std::function<HaylenHandle(const haylen::ui::NavigationClient::Presentation& options)> present;
        std::function<void(HaylenHandle presentation)> dismiss;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool canGoBack() override {
        calls.emplace_back("canGoBack");
        if (answers.canGoBack) {
            return answers.canGoBack();
        }
        return {};
    }

    [[nodiscard]] bool goBack() override {
        calls.emplace_back("goBack");
        if (answers.goBack) {
            return answers.goBack();
        }
        return {};
    }

    [[nodiscard]] HaylenHandle showMessage(const haylen::core::Variant& properties, HaylenOwner owner) override {
        calls.emplace_back("showMessage");
        if (answers.showMessage) {
            return answers.showMessage(properties, owner);
        }
        return {};
    }

    void updateMessage(HaylenHandle message, const haylen::core::Variant& properties) override {
        calls.emplace_back("updateMessage");
        if (answers.updateMessage) {
            answers.updateMessage(message, properties);
        }
    }

    void dismissMessage(HaylenHandle message) override {
        calls.emplace_back("dismissMessage");
        if (answers.dismissMessage) {
            answers.dismissMessage(message);
        }
    }

    void listenMessage(HaylenHandle message, haylen::ui::NavigationClient::MessageEvent event, HaylenCallback heard, HaylenOwner owner) override {
        calls.emplace_back("listenMessage");
        if (answers.listenMessage) {
            answers.listenMessage(message, event, heard, owner);
            return;
        }
        haylen::core::ContractCallback(heard).release();
    }

    [[nodiscard]] HaylenHandle createStack(const haylen::ui::NavigationClient::Stack& options) override {
        calls.emplace_back("createStack");
        if (answers.createStack) {
            return answers.createStack(options);
        }
        return {};
    }

    void push(HaylenHandle stack, haylen::ui::ScreenClient screen, const haylen::ui::NavigationClient::Transition& transition) override {
        calls.emplace_back("push");
        if (answers.push) {
            answers.push(stack, screen, transition);
        }
    }

    void pop(HaylenHandle stack, const haylen::ui::NavigationClient::Transition& transition) override {
        calls.emplace_back("pop");
        if (answers.pop) {
            answers.pop(stack, transition);
        }
    }

    void popToRoot(HaylenHandle stack, const haylen::ui::NavigationClient::Transition& transition) override {
        calls.emplace_back("popToRoot");
        if (answers.popToRoot) {
            answers.popToRoot(stack, transition);
        }
    }

    void replace(HaylenHandle stack, haylen::ui::ScreenClient screen, const haylen::ui::NavigationClient::Transition& transition) override {
        calls.emplace_back("replace");
        if (answers.replace) {
            answers.replace(stack, screen, transition);
        }
    }

    void setEdgeBack(haylen::ui::NavigationClient::EdgeBack value) override {
        calls.emplace_back("setEdgeBack");
        if (answers.setEdgeBack) {
            answers.setEdgeBack(value);
        }
    }

    void closeStack(HaylenHandle stack) override {
        calls.emplace_back("closeStack");
        if (answers.closeStack) {
            answers.closeStack(stack);
        }
    }

    [[nodiscard]] HaylenHandle createTabs(const haylen::ui::NavigationClient::Tabs& options) override {
        calls.emplace_back("createTabs");
        if (answers.createTabs) {
            return answers.createTabs(options);
        }
        return {};
    }

    void selectTab(HaylenHandle tabs, std::string_view id) override {
        calls.emplace_back("selectTab");
        if (answers.selectTab) {
            answers.selectTab(tabs, id);
        }
    }

    [[nodiscard]] HaylenHandle getTabStack(HaylenHandle tabs, std::string_view id) override {
        calls.emplace_back("getTabStack");
        if (answers.getTabStack) {
            return answers.getTabStack(tabs, id);
        }
        return {};
    }

    void closeTabs(HaylenHandle tabs) override {
        calls.emplace_back("closeTabs");
        if (answers.closeTabs) {
            answers.closeTabs(tabs);
        }
    }

    [[nodiscard]] HaylenHandle createSplit(const haylen::ui::NavigationClient::Split& options) override {
        calls.emplace_back("createSplit");
        if (answers.createSplit) {
            return answers.createSplit(options);
        }
        return {};
    }

    void showDetail(HaylenHandle split, haylen::ui::ScreenClient screen, const haylen::ui::NavigationClient::Transition& transition) override {
        calls.emplace_back("showDetail");
        if (answers.showDetail) {
            answers.showDetail(split, screen, transition);
        }
    }

    void clearDetail(HaylenHandle split, const haylen::ui::NavigationClient::Transition& transition) override {
        calls.emplace_back("clearDetail");
        if (answers.clearDetail) {
            answers.clearDetail(split, transition);
        }
    }

    void setSplitLayout(HaylenHandle split, haylen::ui::NavigationClient::SplitLayout layout) override {
        calls.emplace_back("setSplitLayout");
        if (answers.setSplitLayout) {
            answers.setSplitLayout(split, layout);
        }
    }

    [[nodiscard]] HaylenHandle getSplitStack(HaylenHandle split) override {
        calls.emplace_back("getSplitStack");
        if (answers.getSplitStack) {
            return answers.getSplitStack(split);
        }
        return {};
    }

    void closeSplit(HaylenHandle split) override {
        calls.emplace_back("closeSplit");
        if (answers.closeSplit) {
            answers.closeSplit(split);
        }
    }

    [[nodiscard]] HaylenHandle present(const haylen::ui::NavigationClient::Presentation& options) override {
        calls.emplace_back("present");
        if (answers.present) {
            return answers.present(options);
        }
        return {};
    }

    void dismiss(HaylenHandle presentation) override {
        calls.emplace_back("dismiss");
        if (answers.dismiss) {
            answers.dismiss(presentation);
        }
    }
};

} // namespace haylen::test
