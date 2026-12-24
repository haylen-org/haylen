// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `61c9ec4f241aeca1c6dc6164a7abbb8f0efbb0295c7f44194905a12ff445601d`.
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

    HaylenHandle add(const haylen::core::ApplicationsClient::Description& description, haylen::core::ApplicationClient application, HaylenOwner owner) override {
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
