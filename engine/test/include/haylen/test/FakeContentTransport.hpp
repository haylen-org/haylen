// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `2e2ffa63a8af9fbbea4abf84ff1bad49ea8558a68f6f977855b2080152c79663`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/content/TransportProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the service `haylen.content.Transport`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeContentTransport final : public haylen::content::TransportProvider {
  public:
    struct Answers {
        std::function<haylen::content::TransferClient(const haylen::content::TransportClient::Request& request, HaylenCallback events)> fetch;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::content::TransferClient fetch(const haylen::content::TransportClient::Request& request, HaylenCallback events) override {
        calls.emplace_back("fetch");
        if (answers.fetch) {
            return answers.fetch(request, events);
        }
        haylen::core::ContractCallback(events).release();
        return {};
    }
};

} // namespace haylen::test
