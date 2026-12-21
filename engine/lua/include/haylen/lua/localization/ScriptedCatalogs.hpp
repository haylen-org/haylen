// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `5dd38899b1d8981f516c2f339d1dceb30cf18ff91b2fd132aa2e5fb476ab702d`.
#pragma once

#include <exception>
#include <string>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/localization/CatalogsProvider.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::localization {

// The provider of `haylen.localization.Catalogs` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. The catalog of one engine, whose texts the interface of the app and the scripts read in the current language. Keys missing from the current language come from the fallback language, and keys missing from both come back unchanged so the gap shows on screen.
class ScriptedCatalogs final : public haylen::localization::CatalogsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedCatalogs() noexcept : ScriptedProvider(kService) {}

    static constexpr std::string_view kService = "haylen.localization.Catalogs";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string_view getLanguage() noexcept override {
        try {
            // clang-format off
            runMethod("getLanguage", [&](lua_State* L) {
                callMethod(L, 0, 1);
                getLanguageResult = haylen::lua::Stack::read<std::string>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return getLanguageResult;
    }

    [[nodiscard]] std::string_view getFallback() noexcept override {
        try {
            // clang-format off
            runMethod("getFallback", [&](lua_State* L) {
                callMethod(L, 0, 1);
                getFallbackResult = haylen::lua::Stack::read<std::string>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return getFallbackResult;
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
        // clang-format off
        runMethod("getText", [&](lua_State* L) {
            haylen::lua::Stack::push(L, key);
            haylen::lua::VariantConverter::push(L, arguments);
            callMethod(L, 2, 1);
            getTextResult = haylen::lua::Stack::read<std::string>(L, -1);
        });
        // clang-format on
        return getTextResult;
    }

  private:
    std::string getLanguageResult;
    std::string getFallbackResult;
    std::string getTextResult;
};

} // namespace haylen::lua::localization
