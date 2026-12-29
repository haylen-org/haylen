// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `c2cfde02c6cce612f97c73a9c81ddb3a8369d54ed35c45f4ffa5e7b4e82d2db4`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/RoutersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ui.Routers`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiRouters final : public haylen::ui::RoutersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, haylen::ui::RouteScreensClient screens, const haylen::ui::RoutersClient::Options& options)> create;
        std::function<void(HaylenHandle router, std::string_view link, const haylen::ui::NavigationClient::Transition& transition)> open;
        std::function<void(HaylenHandle router, std::string_view location, const haylen::ui::NavigationClient::Transition& transition)> push;
        std::function<haylen::ui::RoutersClient::Match(HaylenHandle router, std::string_view link)> match;
        std::function<std::string_view(HaylenHandle router, haylen::ui::ScreenClient screen)> getLocation;
        std::function<haylen::core::Variant(HaylenHandle router)> save;
        std::function<void(HaylenHandle router, const haylen::core::Variant& state)> restore;
        std::function<std::string_view(HaylenHandle router)> getWaitingLink;
        std::function<void(HaylenHandle router)> dropWaitingLink;
        std::function<void(HaylenHandle router)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, haylen::ui::RouteScreensClient screens, const haylen::ui::RoutersClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, screens, options);
        }
        return {};
    }

    void open(HaylenHandle router, std::string_view link, const haylen::ui::NavigationClient::Transition& transition) override {
        calls.emplace_back("open");
        if (answers.open) {
            answers.open(router, link, transition);
        }
    }

    void push(HaylenHandle router, std::string_view location, const haylen::ui::NavigationClient::Transition& transition) override {
        calls.emplace_back("push");
        if (answers.push) {
            answers.push(router, location, transition);
        }
    }

    [[nodiscard]] haylen::ui::RoutersClient::Match match(HaylenHandle router, std::string_view link) override {
        calls.emplace_back("match");
        if (answers.match) {
            return answers.match(router, link);
        }
        return {};
    }

    [[nodiscard]] std::string_view getLocation(HaylenHandle router, haylen::ui::ScreenClient screen) override {
        calls.emplace_back("getLocation");
        if (answers.getLocation) {
            return answers.getLocation(router, screen);
        }
        return {};
    }

    [[nodiscard]] const haylen::core::Variant& save(HaylenHandle router) override {
        calls.emplace_back("save");
        saveResult = answers.save ? answers.save(router) : haylen::core::Variant();
        return saveResult;
    }

    void restore(HaylenHandle router, const haylen::core::Variant& state) override {
        calls.emplace_back("restore");
        if (answers.restore) {
            answers.restore(router, state);
        }
    }

    [[nodiscard]] std::string_view getWaitingLink(HaylenHandle router) override {
        calls.emplace_back("getWaitingLink");
        if (answers.getWaitingLink) {
            return answers.getWaitingLink(router);
        }
        return {};
    }

    void dropWaitingLink(HaylenHandle router) override {
        calls.emplace_back("dropWaitingLink");
        if (answers.dropWaitingLink) {
            answers.dropWaitingLink(router);
        }
    }

    void release(HaylenHandle router) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(router);
        }
    }

  private:
    haylen::core::Variant saveResult;
};

} // namespace haylen::test
