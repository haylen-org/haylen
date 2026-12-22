// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `883ab6c56309630ecc9c1edaba3aa1d7b119bbcb8c4fb97a14f4ea92812140dd`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ApplicationsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.Applications`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreApplications final : public haylen::core::ApplicationsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(const haylen::core::ApplicationsClient::Description& description, haylen::core::ApplicationClient application, HaylenOwner owner)> add;
        std::function<void(HaylenHandle application)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(const haylen::core::ApplicationsClient::Description& description, haylen::core::ApplicationClient application, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(description, application, owner);
        }
        return {};
    }

    void remove(HaylenHandle application) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(application);
        }
    }
};

} // namespace haylen::test
