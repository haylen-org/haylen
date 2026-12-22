// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `a4a39138d9037066ee7d2acc57a4ad4c698b1af1beed0434fb290a1fea2fd2cf`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/lua/ServicesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.lua.Services`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeLuaServices final : public haylen::lua::ServicesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::lua::ServiceClient service, HaylenOwner owner)> add;
        std::function<void(HaylenHandle service)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::lua::ServiceClient service, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, service, owner);
        }
        return {};
    }

    void remove(HaylenHandle service) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(service);
        }
    }
};

} // namespace haylen::test
