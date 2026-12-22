// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `51f9290f00d75a304fcd832d94fac6e14db158c08f5b1881b6cfa2e1c9964208`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/debug/MonitorsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.debug.Monitors`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeDebugMonitors final : public haylen::debug::MonitorsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::debug::MonitorClient monitor, HaylenOwner owner)> add;
        std::function<void(HaylenHandle monitor)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::debug::MonitorClient monitor, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, monitor, owner);
        }
        return {};
    }

    void remove(HaylenHandle monitor) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(monitor);
        }
    }
};

} // namespace haylen::test
