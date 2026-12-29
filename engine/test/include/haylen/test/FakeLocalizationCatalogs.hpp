// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `a90c75ac6b6faac6a99abb81ef656a90199f4e62cac9f9fff29f267bc2cecc5a`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/localization/CatalogsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.localization.Catalogs`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeLocalizationCatalogs final : public haylen::localization::CatalogsProvider {
  public:
    struct Answers {
        std::function<std::string_view()> getLanguage;
        std::function<std::string_view()> getFallback;
        std::function<void(std::string_view language)> setLanguage;
        std::function<void()> followSystem;
        std::function<bool()> isFollowingSystem;
        std::function<void(std::string_view language)> setFallback;
        std::function<HaylenHandle(std::string_view language, const haylen::core::Variant& texts, HaylenOwner owner)> addTexts;
        std::function<void(HaylenHandle texts)> removeTexts;
        std::function<std::uint32_t()> getLanguageCount;
        std::function<std::string_view(std::uint32_t index)> getLanguageAt;
        std::function<std::string_view(std::string_view tag)> findBestMatch;
        std::function<bool(std::string_view language)> isRightToLeft;
        std::function<haylen::localization::PluralRuleClient::Category(std::string_view language, double count)> selectPlural;
        std::function<haylen::localization::PluralRuleClient::Category(std::string_view language, double count)> selectOrdinal;
        std::function<void(bool value)> setPseudo;
        std::function<bool()> isPseudo;
        std::function<std::uint64_t()> getRevision;
        std::function<bool(std::string_view key)> has;
        std::function<std::string_view(std::string_view key, const haylen::core::Variant& arguments)> getText;
        std::function<std::string_view(std::string_view path)> getAssetPath;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view getLanguage() noexcept override {
        calls.emplace_back("getLanguage");
        if (answers.getLanguage) {
            return answers.getLanguage();
        }
        return {};
    }

    [[nodiscard]] std::string_view getFallback() noexcept override {
        calls.emplace_back("getFallback");
        if (answers.getFallback) {
            return answers.getFallback();
        }
        return {};
    }

    void setLanguage(std::string_view language) override {
        calls.emplace_back("setLanguage");
        if (answers.setLanguage) {
            answers.setLanguage(language);
        }
    }

    void followSystem() noexcept override {
        calls.emplace_back("followSystem");
        if (answers.followSystem) {
            answers.followSystem();
        }
    }

    [[nodiscard]] bool isFollowingSystem() noexcept override {
        calls.emplace_back("isFollowingSystem");
        if (answers.isFollowingSystem) {
            return answers.isFollowingSystem();
        }
        return {};
    }

    void setFallback(std::string_view language) override {
        calls.emplace_back("setFallback");
        if (answers.setFallback) {
            answers.setFallback(language);
        }
    }

    HaylenHandle addTexts(std::string_view language, const haylen::core::Variant& texts, HaylenOwner owner) override {
        calls.emplace_back("addTexts");
        if (answers.addTexts) {
            return answers.addTexts(language, texts, owner);
        }
        return {};
    }

    void removeTexts(HaylenHandle texts) override {
        calls.emplace_back("removeTexts");
        if (answers.removeTexts) {
            answers.removeTexts(texts);
        }
    }

    [[nodiscard]] std::uint32_t getLanguageCount() noexcept override {
        calls.emplace_back("getLanguageCount");
        if (answers.getLanguageCount) {
            return answers.getLanguageCount();
        }
        return {};
    }

    [[nodiscard]] std::string_view getLanguageAt(std::uint32_t index) override {
        calls.emplace_back("getLanguageAt");
        if (answers.getLanguageAt) {
            return answers.getLanguageAt(index);
        }
        return {};
    }

    [[nodiscard]] std::string_view findBestMatch(std::string_view tag) override {
        calls.emplace_back("findBestMatch");
        if (answers.findBestMatch) {
            return answers.findBestMatch(tag);
        }
        return {};
    }

    [[nodiscard]] bool isRightToLeft(std::string_view language) override {
        calls.emplace_back("isRightToLeft");
        if (answers.isRightToLeft) {
            return answers.isRightToLeft(language);
        }
        return {};
    }

    [[nodiscard]] haylen::localization::PluralRuleClient::Category selectPlural(std::string_view language, double count) override {
        calls.emplace_back("selectPlural");
        if (answers.selectPlural) {
            return answers.selectPlural(language, count);
        }
        return {};
    }

    [[nodiscard]] haylen::localization::PluralRuleClient::Category selectOrdinal(std::string_view language, double count) override {
        calls.emplace_back("selectOrdinal");
        if (answers.selectOrdinal) {
            return answers.selectOrdinal(language, count);
        }
        return {};
    }

    void setPseudo(bool value) noexcept override {
        calls.emplace_back("setPseudo");
        if (answers.setPseudo) {
            answers.setPseudo(value);
        }
    }

    [[nodiscard]] bool isPseudo() noexcept override {
        calls.emplace_back("isPseudo");
        if (answers.isPseudo) {
            return answers.isPseudo();
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getRevision() noexcept override {
        calls.emplace_back("getRevision");
        if (answers.getRevision) {
            return answers.getRevision();
        }
        return {};
    }

    [[nodiscard]] bool has(std::string_view key) noexcept override {
        calls.emplace_back("has");
        if (answers.has) {
            return answers.has(key);
        }
        return {};
    }

    [[nodiscard]] std::string_view getText(std::string_view key, const haylen::core::Variant& arguments) override {
        calls.emplace_back("getText");
        if (answers.getText) {
            return answers.getText(key, arguments);
        }
        return {};
    }

    [[nodiscard]] std::string_view getAssetPath(std::string_view path) override {
        calls.emplace_back("getAssetPath");
        if (answers.getAssetPath) {
            return answers.getAssetPath(path);
        }
        return {};
    }
};

} // namespace haylen::test
