// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `2c4dc7ebad6dc3d52dbdd5a9a20a359e028d796597d948441f98661fc5769bda`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/ComponentControlProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.ui.ComponentControl`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiComponentControl final : public haylen::ui::ComponentControlProvider {
  public:
    struct Answers {
        std::function<void(HaylenInstance node, const haylen::ui::LayerClient::Pointer& event)> handlePointer;
        std::function<bool(HaylenInstance node, const haylen::ui::LayerClient::Key& event)> handleKey;
        std::function<bool(HaylenInstance node, const haylen::ui::LayerClient::Action& event)> handleAction;
        std::function<std::uint32_t(HaylenInstance node)> getStates;
        std::function<bool(HaylenInstance node, haylen::ui::AccessibilityElementsClient elements)> describe;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void handlePointer(HaylenInstance node, const haylen::ui::LayerClient::Pointer& event) override {
        calls.emplace_back("handlePointer");
        if (answers.handlePointer) {
            answers.handlePointer(node, event);
        }
    }

    [[nodiscard]] bool handleKey(HaylenInstance node, const haylen::ui::LayerClient::Key& event) override {
        calls.emplace_back("handleKey");
        if (answers.handleKey) {
            return answers.handleKey(node, event);
        }
        return {};
    }

    [[nodiscard]] bool handleAction(HaylenInstance node, const haylen::ui::LayerClient::Action& event) override {
        calls.emplace_back("handleAction");
        if (answers.handleAction) {
            return answers.handleAction(node, event);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getStates(HaylenInstance node) override {
        calls.emplace_back("getStates");
        if (answers.getStates) {
            return answers.getStates(node);
        }
        return {};
    }

    [[nodiscard]] bool describe(HaylenInstance node, haylen::ui::AccessibilityElementsClient elements) override {
        calls.emplace_back("describe");
        if (answers.describe) {
            return answers.describe(node, elements);
        }
        return {};
    }
};

} // namespace haylen::test
