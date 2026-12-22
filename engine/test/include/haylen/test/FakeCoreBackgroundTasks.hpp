// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `434526ca75b32660b237dec8c38510d0de795aec73d63ed83f623ff415ccad0f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/BackgroundTasksProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.BackgroundTasks`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreBackgroundTasks final : public haylen::core::BackgroundTasksProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::core::BackgroundTaskClient task, const haylen::core::BackgroundTasksClient::Description& description, HaylenOwner owner)> add;
        std::function<void(HaylenHandle task)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::core::BackgroundTaskClient task, const haylen::core::BackgroundTasksClient::Description& description, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(task, description, owner);
        }
        return {};
    }

    void remove(HaylenHandle task) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(task);
        }
    }
};

} // namespace haylen::test
