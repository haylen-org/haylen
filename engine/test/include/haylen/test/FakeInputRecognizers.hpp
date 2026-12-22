// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `5ca0065e1bc6f282334c8820cd8a7b85f1e7bc261a5f9210a3d6f7b51a1c57d8`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/input/RecognizersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.input.Recognizers`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputRecognizers final : public haylen::input::RecognizersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::input::RecognizerClient recognizer, std::span<const HaylenString> types, HaylenOwner owner)> add;
        std::function<void(HaylenHandle recognizer)> remove;
        std::function<void(HaylenHandle recognizer, const haylen::input::RecognizersClient::Gesture& gesture)> emit;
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
};

} // namespace haylen::test
