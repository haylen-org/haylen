// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `aafad9478b8e7cf1230c8186f92791c9cc1bad8bb582173418f1038cc44dbe85`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/xr/ExtensionsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.xr.Extensions`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeXrExtensions final : public haylen::xr::ExtensionsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::xr::ExtensionClient extension, HaylenOwner owner)> add;
        std::function<void(HaylenHandle extension)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::xr::ExtensionClient extension, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(extension, owner);
        }
        return {};
    }

    void remove(HaylenHandle extension) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(extension);
        }
    }
};

} // namespace haylen::test
