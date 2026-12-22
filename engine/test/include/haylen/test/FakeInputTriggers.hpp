// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `5ee2cf42828ddee7025f0b68a65c7afd111ddac7a1ec1284c6cce4bafd4524c3`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/input/TriggersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.input.Triggers`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputTriggers final : public haylen::input::TriggersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::input::TriggerClient trigger, HaylenOwner owner)> add;
        std::function<void(HaylenHandle trigger)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::input::TriggerClient trigger, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, trigger, owner);
        }
        return {};
    }

    void remove(HaylenHandle trigger) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(trigger);
        }
    }
};

} // namespace haylen::test
