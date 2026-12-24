// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `7c8217fa09fcbbcb62f769560cff9000c7e9cf4b775263a811b137e31ae808ea`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/HttpInterceptorsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.net.HttpInterceptors`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetHttpInterceptors final : public haylen::net::HttpInterceptorsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::net::HttpInterceptorClient interceptor, HaylenOwner owner)> add;
        std::function<void(HaylenHandle interceptor)> remove;
        std::function<haylen::net::HttpInterceptorClient(std::string_view name)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view name, haylen::net::HttpInterceptorClient interceptor, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, interceptor, owner);
        }
        return {};
    }

    void remove(HaylenHandle interceptor) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(interceptor);
        }
    }

    [[nodiscard]] haylen::net::HttpInterceptorClient find(std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }
};

} // namespace haylen::test
