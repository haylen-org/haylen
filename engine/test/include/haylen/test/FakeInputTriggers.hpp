// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `9dcf05ad9e073ee30ab54bd8a7dad9d42c7060c3fabd27cf212e4ff6251858ec`.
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

    HaylenHandle add(std::string_view name, haylen::input::TriggerClient trigger, HaylenOwner owner) override {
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
