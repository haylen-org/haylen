// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `e1a286e81c6d4852e7acd6ceb77fa2cc0bad9094c496557f53d567ad45063992`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/scenes/SceneTypesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.scenes.SceneTypes`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeScenesSceneTypes final : public haylen::scenes::SceneTypesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::scenes::SceneTypeClient type, HaylenOwner owner)> add;
        std::function<void(HaylenHandle type)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view name, haylen::scenes::SceneTypeClient type, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, type, owner);
        }
        return {};
    }

    void remove(HaylenHandle type) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(type);
        }
    }
};

} // namespace haylen::test
