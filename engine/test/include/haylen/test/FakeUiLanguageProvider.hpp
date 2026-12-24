// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `944614c4b85c31fcaf34cecd85500862ff8c49766ef3e6407f28cf553b808726`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/ui/LanguageProviderProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.ui.LanguageProvider`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiLanguageProvider final : public haylen::ui::LanguageProviderProvider {
  public:
    struct Answers {
        std::function<void(const haylen::ui::LanguageProviderClient::Request& request, HaylenCallback done)> suggest;
        std::function<void(const haylen::ui::LanguageProviderClient::Request& request, HaylenCallback done)> hover;
        std::function<void(const haylen::ui::LanguageProviderClient::Request& request, HaylenCallback done)> signature;
        std::function<void(const haylen::ui::LanguageProviderClient::Request& request, HaylenCallback done)> findActions;
        std::function<void(const haylen::ui::LanguageProviderClient::Request& request, HaylenCallback done)> format;
        std::function<void(const haylen::ui::LanguageProviderClient::Request& request, HaylenCallback done)> diagnose;
        std::function<void(std::uint64_t id)> cancel;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void suggest(const haylen::ui::LanguageProviderClient::Request& request, HaylenCallback done) override {
        calls.emplace_back("suggest");
        if (answers.suggest) {
            answers.suggest(request, done);
            return;
        }
        haylen::ui::LanguageProviderProvider::suggest(request, done);
    }

    void hover(const haylen::ui::LanguageProviderClient::Request& request, HaylenCallback done) override {
        calls.emplace_back("hover");
        if (answers.hover) {
            answers.hover(request, done);
            return;
        }
        haylen::ui::LanguageProviderProvider::hover(request, done);
    }

    void signature(const haylen::ui::LanguageProviderClient::Request& request, HaylenCallback done) override {
        calls.emplace_back("signature");
        if (answers.signature) {
            answers.signature(request, done);
            return;
        }
        haylen::ui::LanguageProviderProvider::signature(request, done);
    }

    void findActions(const haylen::ui::LanguageProviderClient::Request& request, HaylenCallback done) override {
        calls.emplace_back("findActions");
        if (answers.findActions) {
            answers.findActions(request, done);
            return;
        }
        haylen::ui::LanguageProviderProvider::findActions(request, done);
    }

    void format(const haylen::ui::LanguageProviderClient::Request& request, HaylenCallback done) override {
        calls.emplace_back("format");
        if (answers.format) {
            answers.format(request, done);
            return;
        }
        haylen::ui::LanguageProviderProvider::format(request, done);
    }

    void diagnose(const haylen::ui::LanguageProviderClient::Request& request, HaylenCallback done) override {
        calls.emplace_back("diagnose");
        if (answers.diagnose) {
            answers.diagnose(request, done);
            return;
        }
        haylen::ui::LanguageProviderProvider::diagnose(request, done);
    }

    void cancel(std::uint64_t id) override {
        calls.emplace_back("cancel");
        if (answers.cancel) {
            answers.cancel(id);
            return;
        }
        haylen::ui::LanguageProviderProvider::cancel(id);
    }
};

} // namespace haylen::test
