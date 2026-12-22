// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `f50858f4e6e0a28c0265da8f8952143f5d8ccf9fb8c6097336f1574108affb02`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/NativeViewProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.platform.NativeView`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformNativeView final : public haylen::platform::NativeViewProvider {
  public:
    struct Answers {
        std::function<void(const haylen::platform::NativeViewClient::Frame& frame)> update;
        std::function<void(std::string_view params)> setParams;
        std::function<void(const haylen::platform::NativeViewClient::Pointer& pointer)> pointer;
        std::function<void(const haylen::platform::NativeViewClient::Key& key)> key;
        std::function<void(std::string_view text)> text;
        std::function<void(haylen::platform::NativeViewClient::FocusEntry entry)> focus;
        std::function<void()> blur;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void update(const haylen::platform::NativeViewClient::Frame& frame) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(frame);
        }
    }

    void setParams(std::string_view params) noexcept override {
        calls.emplace_back("setParams");
        if (answers.setParams) {
            answers.setParams(params);
        }
    }

    void pointer(const haylen::platform::NativeViewClient::Pointer& pointer) override {
        calls.emplace_back("pointer");
        if (answers.pointer) {
            answers.pointer(pointer);
        }
    }

    void key(const haylen::platform::NativeViewClient::Key& key) override {
        calls.emplace_back("key");
        if (answers.key) {
            answers.key(key);
        }
    }

    void text(std::string_view text) noexcept override {
        calls.emplace_back("text");
        if (answers.text) {
            answers.text(text);
        }
    }

    void focus(haylen::platform::NativeViewClient::FocusEntry entry) noexcept override {
        calls.emplace_back("focus");
        if (answers.focus) {
            answers.focus(entry);
        }
    }

    void blur() noexcept override {
        calls.emplace_back("blur");
        if (answers.blur) {
            answers.blur();
        }
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
