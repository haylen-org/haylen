// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8a950a5ecc7da662e908e53cbdc97eedbd474f63dde88bb4927ba7ad62511f4d`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/localization/CatalogsProvider.hpp"
#include "haylen/localization/PluralRuleClient.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::localization {

// The provider of the service `haylen.localization.Catalogs` that a Lua table gives, calling the method of the table with the name of each function. The catalog of one engine, whose texts the interface of the app and the scripts read in the current language. Keys missing from the current language come from the fallback language, and keys missing from both come back unchanged so the gap shows on screen.
class ScriptedCatalogsProvider final : public haylen::localization::CatalogsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedCatalogsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.localization.Catalogs";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getLanguage", "getFallback", "setLanguage", "followSystem", "isFollowingSystem", "setFallback", "addTexts", "removeTexts", "getLanguageCount", "getLanguageAt", "findBestMatch", "isRightToLeft", "selectPlural", "selectOrdinal", "setPseudo", "isPseudo", "getRevision", "has", "getText", "getAssetPath"});
    }

    [[nodiscard]] std::string_view getLanguage() noexcept override {
        results.clear();
        std::string_view result{};
        try {
            // clang-format off
            runMethod("getLanguage", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] std::string_view getFallback() noexcept override {
        results.clear();
        std::string_view result{};
        try {
            // clang-format off
            runMethod("getFallback", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void setLanguage(std::string_view language) override {
        // clang-format off
        runMethod("setLanguage", [&](lua_State* L) {
            haylen::lua::Stack::push(L, language);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void followSystem() noexcept override {
        try {
            // clang-format off
            runMethod("followSystem", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] bool isFollowingSystem() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isFollowingSystem", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void setFallback(std::string_view language) override {
        // clang-format off
        runMethod("setFallback", [&](lua_State* L) {
            haylen::lua::Stack::push(L, language);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    HaylenHandle addTexts(std::string_view language, const haylen::core::Variant& texts, HaylenOwner owner) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("addTexts", [&](lua_State* L) {
            haylen::lua::Stack::push(L, language);
            haylen::lua::VariantConverter::push(L, texts);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void removeTexts(HaylenHandle texts) override {
        // clang-format off
        runMethod("removeTexts", [&](lua_State* L) {
            haylen::lua::Stack::push(L, texts);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::uint32_t getLanguageCount() noexcept override {
        std::uint32_t result{};
        try {
            // clang-format off
            runMethod("getLanguageCount", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] std::string_view getLanguageAt(std::uint32_t index) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("getLanguageAt", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::string_view findBestMatch(std::string_view tag) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("findBestMatch", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tag);
            callMethod(L, 1, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] bool isRightToLeft(std::string_view language) override {
        bool result{};
        // clang-format off
        runMethod("isRightToLeft", [&](lua_State* L) {
            haylen::lua::Stack::push(L, language);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::localization::PluralRuleClient::Category selectPlural(std::string_view language, double count) override {
        haylen::localization::PluralRuleClient::Category result{};
        // clang-format off
        runMethod("selectPlural", [&](lua_State* L) {
            haylen::lua::Stack::push(L, language);
            haylen::lua::Stack::push(L, count);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<haylen::localization::PluralRuleClient::Category>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::localization::PluralRuleClient::Category selectOrdinal(std::string_view language, double count) override {
        haylen::localization::PluralRuleClient::Category result{};
        // clang-format off
        runMethod("selectOrdinal", [&](lua_State* L) {
            haylen::lua::Stack::push(L, language);
            haylen::lua::Stack::push(L, count);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<haylen::localization::PluralRuleClient::Category>(L, -1);
        });
        // clang-format on
        return result;
    }

    void setPseudo(bool value) noexcept override {
        try {
            // clang-format off
            runMethod("setPseudo", [&](lua_State* L) {
                haylen::lua::Stack::push(L, value);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] bool isPseudo() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isPseudo", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] std::uint64_t getRevision() noexcept override {
        std::uint64_t result{};
        try {
            // clang-format off
            runMethod("getRevision", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint64_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] bool has(std::string_view key) noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("has", [&](lua_State* L) {
                haylen::lua::Stack::push(L, key);
                callMethod(L, 1, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] std::string_view getText(std::string_view key, const haylen::core::Variant& arguments) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("getText", [&](lua_State* L) {
            haylen::lua::Stack::push(L, key);
            haylen::lua::VariantConverter::push(L, arguments);
            callMethod(L, 2, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::string_view getAssetPath(std::string_view path) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("getAssetPath", [&](lua_State* L) {
            haylen::lua::Stack::push(L, path);
            callMethod(L, 1, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

  private:
    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::localization
