// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `457153e3cb95333d3c0588475deccc58e543efd3635bb756b85fb46868efd7f0`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/input/ActionSourcesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.input.ActionSources`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputActionSources final : public haylen::input::ActionSourcesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(const haylen::input::ActionSourcesClient::Description& description, haylen::input::ActionSourceClient source, HaylenOwner owner)> add;
        std::function<void(HaylenHandle source)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(const haylen::input::ActionSourcesClient::Description& description, haylen::input::ActionSourceClient source, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(description, source, owner);
        }
        return {};
    }

    void remove(HaylenHandle source) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(source);
        }
    }
};

} // namespace haylen::test
