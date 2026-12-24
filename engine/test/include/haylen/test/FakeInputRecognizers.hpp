// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `efa7e7d367874984c70442924ce04becc548d12edd075d9a3e77759709598084`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/input/RecognizersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.input.Recognizers`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputRecognizers final : public haylen::input::RecognizersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::input::RecognizerClient recognizer, std::span<const HaylenString> types, HaylenOwner owner)> add;
        std::function<void(HaylenHandle recognizer)> remove;
        std::function<void(HaylenHandle recognizer, const haylen::input::RecognizersClient::Gesture& gesture)> emit;
        std::function<void(HaylenCallback heard, HaylenOwner owner)> listen;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(haylen::input::RecognizerClient recognizer, std::span<const HaylenString> types, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(recognizer, types, owner);
        }
        return {};
    }

    void remove(HaylenHandle recognizer) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(recognizer);
        }
    }

    void emit(HaylenHandle recognizer, const haylen::input::RecognizersClient::Gesture& gesture) override {
        calls.emplace_back("emit");
        if (answers.emit) {
            answers.emit(recognizer, gesture);
        }
    }

    void listen(HaylenCallback heard, HaylenOwner owner) override {
        calls.emplace_back("listen");
        if (answers.listen) {
            answers.listen(heard, owner);
            return;
        }
        haylen::core::ContractCallback(heard).release();
    }
};

} // namespace haylen::test
