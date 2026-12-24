// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `ad94249b4c66cd5c88a671e64df1da429808d39500bd80b1d836acd25235e6b5`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/xr/RuntimesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.xr.Runtimes`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeXrRuntimes final : public haylen::xr::RuntimesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::xr::RuntimeClient runtime, HaylenOwner owner)> add;
        std::function<void(HaylenHandle runtime)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(haylen::xr::RuntimeClient runtime, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(runtime, owner);
        }
        return {};
    }

    void remove(HaylenHandle runtime) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(runtime);
        }
    }
};

} // namespace haylen::test
