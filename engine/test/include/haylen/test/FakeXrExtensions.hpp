// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `acbd177633748f39fe465c006fe39417e21a11f0dff43b7cbf662e819f8625fd`.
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

    HaylenHandle add(haylen::xr::ExtensionClient extension, HaylenOwner owner) override {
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
