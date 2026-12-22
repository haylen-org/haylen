// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `83f9e545e4e2e6ff784d186c591ceb28ee4f5406e7cf7a05eeffc03f768b0440`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/net/HttpProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.net.Http`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetHttp final : public haylen::net::HttpProvider {
  public:
    struct Answers {
        std::function<std::uint64_t(const haylen::net::HttpClient::Request& info, HaylenCallback done)> send;
        std::function<void(std::uint64_t request)> cancel;
        std::function<void(std::uint64_t request, std::string_view name, std::string_view value)> setHeader;
        std::function<void(std::uint64_t request, std::string_view name)> removeHeader;
        std::function<void(std::uint64_t request, std::string_view url)> setUrl;
        std::function<void(std::uint64_t request, const haylen::net::HttpClient::Response& response)> answer;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint64_t send(const haylen::net::HttpClient::Request& info, HaylenCallback done) override {
        calls.emplace_back("send");
        if (answers.send) {
            return answers.send(info, done);
        }
        haylen::core::ContractCallback(done).release();
        return {};
    }

    void cancel(std::uint64_t request) noexcept override {
        calls.emplace_back("cancel");
        if (answers.cancel) {
            answers.cancel(request);
        }
    }

    void setHeader(std::uint64_t request, std::string_view name, std::string_view value) override {
        calls.emplace_back("setHeader");
        if (answers.setHeader) {
            answers.setHeader(request, name, value);
        }
    }

    void removeHeader(std::uint64_t request, std::string_view name) override {
        calls.emplace_back("removeHeader");
        if (answers.removeHeader) {
            answers.removeHeader(request, name);
        }
    }

    void setUrl(std::uint64_t request, std::string_view url) override {
        calls.emplace_back("setUrl");
        if (answers.setUrl) {
            answers.setUrl(request, url);
        }
    }

    void answer(std::uint64_t request, const haylen::net::HttpClient::Response& response) override {
        calls.emplace_back("answer");
        if (answers.answer) {
            answers.answer(request, response);
        }
    }
};

} // namespace haylen::test
