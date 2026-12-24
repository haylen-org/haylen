// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `b5d433f0c169ab8238ce7a4c48104976710afcbc149b0953c463e9de8e37ca61`.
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

    [[nodiscard]] HaylenHandle add(haylen::input::RecognizerClient recognizer, std::span<const HaylenString> types, HaylenOwner owner) override {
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
