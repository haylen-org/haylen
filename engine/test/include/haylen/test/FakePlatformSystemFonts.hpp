// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `ee05519a0ecd07113a669bb6bd8113d381d11221eeb3934bbe8065ba3db2d43a`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/SystemFontsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.SystemFonts`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformSystemFonts final : public haylen::platform::SystemFontsProvider {
  public:
    struct Answers {
        std::function<haylen::platform::SystemFontsClient::Face(std::uint32_t codePoint)> find;
        std::function<std::span<const std::byte>(const haylen::platform::SystemFontsClient::Face& face)> read;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::SystemFontsClient::Face find(std::uint32_t codePoint) noexcept override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(codePoint);
        }
        return {};
    }

    [[nodiscard]] std::span<const std::byte> read(const haylen::platform::SystemFontsClient::Face& face) override {
        calls.emplace_back("read");
        if (answers.read) {
            return answers.read(face);
        }
        return {};
    }
};

} // namespace haylen::test
