// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `00a2cbb4eec7d7f44f7cc337811387da8ed7cdd43a25aae3f449a65fa2a402bb`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/NativeViewContentProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.platform.NativeViewContent`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformNativeViewContent final : public haylen::platform::NativeViewContentProvider {
  public:
    struct Answers {
        std::function<std::uint64_t()> getWindow;
        std::function<std::string_view()> getAccessible;
        std::function<void(std::string_view params)> setParams;
        std::function<void(bool visible)> setVisible;
        std::function<void(const haylen::platform::NativeViewClient::Pointer& pointer)> pointer;
        std::function<void(const haylen::platform::NativeViewClient::Key& key)> key;
        std::function<void(std::string_view text)> text;
        std::function<void(haylen::platform::NativeViewClient::FocusEntry entry)> focus;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint64_t getWindow() noexcept override {
        calls.emplace_back("getWindow");
        if (answers.getWindow) {
            return answers.getWindow();
        }
        return haylen::platform::NativeViewContentProvider::getWindow();
    }

    [[nodiscard]] std::string_view getAccessible() noexcept override {
        calls.emplace_back("getAccessible");
        if (answers.getAccessible) {
            return answers.getAccessible();
        }
        return haylen::platform::NativeViewContentProvider::getAccessible();
    }

    void setParams(std::string_view params) noexcept override {
        calls.emplace_back("setParams");
        if (answers.setParams) {
            answers.setParams(params);
            return;
        }
        haylen::platform::NativeViewContentProvider::setParams(params);
    }

    void setVisible(bool visible) noexcept override {
        calls.emplace_back("setVisible");
        if (answers.setVisible) {
            answers.setVisible(visible);
            return;
        }
        haylen::platform::NativeViewContentProvider::setVisible(visible);
    }

    void pointer(const haylen::platform::NativeViewClient::Pointer& pointer) override {
        calls.emplace_back("pointer");
        if (answers.pointer) {
            answers.pointer(pointer);
            return;
        }
        haylen::platform::NativeViewContentProvider::pointer(pointer);
    }

    void key(const haylen::platform::NativeViewClient::Key& key) override {
        calls.emplace_back("key");
        if (answers.key) {
            answers.key(key);
            return;
        }
        haylen::platform::NativeViewContentProvider::key(key);
    }

    void text(std::string_view text) noexcept override {
        calls.emplace_back("text");
        if (answers.text) {
            answers.text(text);
            return;
        }
        haylen::platform::NativeViewContentProvider::text(text);
    }

    void focus(haylen::platform::NativeViewClient::FocusEntry entry) noexcept override {
        calls.emplace_back("focus");
        if (answers.focus) {
            answers.focus(entry);
            return;
        }
        haylen::platform::NativeViewContentProvider::focus(entry);
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
