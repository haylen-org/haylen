// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `0d1c588e7477d688836e319fac55ea0989b257942b50f9e8119ed16f4d45f8a7`.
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
        std::function<HaylenHandle(const haylen::net::HttpClient::Request& info, const haylen::net::HttpClient::SendOptions& options, HaylenCallback done)> send;
        std::function<void(HaylenHandle request)> cancel;
        std::function<void(HaylenHandle request, std::string_view name, std::string_view value)> setHeader;
        std::function<void(HaylenHandle request, std::string_view name)> removeHeader;
        std::function<void(HaylenHandle request, std::string_view url)> setUrl;
        std::function<void(HaylenHandle request, const haylen::net::HttpClient::Response& response)> answer;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle send(const haylen::net::HttpClient::Request& info, const haylen::net::HttpClient::SendOptions& options, HaylenCallback done) override {
        calls.emplace_back("send");
        if (answers.send) {
            return answers.send(info, options, done);
        }
        haylen::core::ContractCallback(done).release();
        return {};
    }

    void cancel(HaylenHandle request) noexcept override {
        calls.emplace_back("cancel");
        if (answers.cancel) {
            answers.cancel(request);
        }
    }

    void setHeader(HaylenHandle request, std::string_view name, std::string_view value) override {
        calls.emplace_back("setHeader");
        if (answers.setHeader) {
            answers.setHeader(request, name, value);
        }
    }

    void removeHeader(HaylenHandle request, std::string_view name) override {
        calls.emplace_back("removeHeader");
        if (answers.removeHeader) {
            answers.removeHeader(request, name);
        }
    }

    void setUrl(HaylenHandle request, std::string_view url) override {
        calls.emplace_back("setUrl");
        if (answers.setUrl) {
            answers.setUrl(request, url);
        }
    }

    void answer(HaylenHandle request, const haylen::net::HttpClient::Response& response) override {
        calls.emplace_back("answer");
        if (answers.answer) {
            answers.answer(request, response);
        }
    }
};

} // namespace haylen::test
