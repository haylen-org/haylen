// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `6b04c2f63b9f1712abf0475d8b26e049bf309ceed1b3445316196bd0cb171a13`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/HttpInterceptorProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.net.HttpInterceptor`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetHttpInterceptor final : public haylen::net::HttpInterceptorProvider {
  public:
    struct Answers {
        std::function<void(std::uint64_t request, const haylen::net::HttpClient::Request& info)> prepare;
        std::function<bool()> hearsContent;
        std::function<void(const haylen::net::HttpClient::Request& info, const haylen::net::HttpClient::Answer& answer)> complete;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void prepare(std::uint64_t request, const haylen::net::HttpClient::Request& info) override {
        calls.emplace_back("prepare");
        if (answers.prepare) {
            answers.prepare(request, info);
        }
    }

    [[nodiscard]] bool hearsContent() noexcept override {
        calls.emplace_back("hearsContent");
        if (answers.hearsContent) {
            return answers.hearsContent();
        }
        return {};
    }

    void complete(const haylen::net::HttpClient::Request& info, const haylen::net::HttpClient::Answer& answer) override {
        calls.emplace_back("complete");
        if (answers.complete) {
            answers.complete(info, answer);
        }
    }
};

} // namespace haylen::test
