// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `f504904ff3475825e527ad0731f51098b43420d293ae709347a4d1927e7615cb`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/HostAppProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.HostApp`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformHostApp final : public haylen::platform::HostAppProvider {
  public:
    struct Answers {
        std::function<void(std::string_view name, std::string_view data)> send;
        std::function<HaylenHandle(HaylenCallback listener, HaylenOwner owner)> listen;
        std::function<void(HaylenHandle listener)> removeListener;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void send(std::string_view name, std::string_view data) override {
        calls.emplace_back("send");
        if (answers.send) {
            answers.send(name, data);
        }
    }

    [[nodiscard]] HaylenHandle listen(HaylenCallback listener, HaylenOwner owner) override {
        calls.emplace_back("listen");
        if (answers.listen) {
            return answers.listen(listener, owner);
        }
        haylen::core::ContractCallback(listener).release();
        return {};
    }

    void removeListener(HaylenHandle listener) override {
        calls.emplace_back("removeListener");
        if (answers.removeListener) {
            answers.removeListener(listener);
        }
    }
};

} // namespace haylen::test
