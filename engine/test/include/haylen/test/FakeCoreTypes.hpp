// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `6d7c5b0fe31f0501bd10bbd92a574a4b11ef9a7fbf8123159754662ddec33b3e`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/TypesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.Types`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreTypes final : public haylen::core::TypesProvider {
  public:
    struct Answers {
        std::function<std::uint32_t(const haylen::core::TypesClient::Definition& definition, haylen::core::TypeAccessorsClient accessors)> add;
        std::function<std::uint32_t(std::string_view name)> find;
        std::function<std::uint32_t(std::uint32_t type, std::string_view name)> findProperty;
        std::function<std::uint32_t(std::uint32_t type, std::string_view name)> findMethod;
        std::function<haylen::core::Variant(HaylenInstance target, std::uint32_t property)> read;
        std::function<void(HaylenInstance target, std::uint32_t property, const haylen::core::Variant& value)> write;
        std::function<haylen::core::Variant(HaylenInstance target, std::uint32_t method, std::span<const HaylenVariant> arguments)> invoke;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint32_t add(const haylen::core::TypesClient::Definition& definition, haylen::core::TypeAccessorsClient accessors) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(definition, accessors);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t find(std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t findProperty(std::uint32_t type, std::string_view name) override {
        calls.emplace_back("findProperty");
        if (answers.findProperty) {
            return answers.findProperty(type, name);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t findMethod(std::uint32_t type, std::string_view name) override {
        calls.emplace_back("findMethod");
        if (answers.findMethod) {
            return answers.findMethod(type, name);
        }
        return {};
    }

    [[nodiscard]] const haylen::core::Variant& read(HaylenInstance target, std::uint32_t property) override {
        calls.emplace_back("read");
        readResult = answers.read ? answers.read(target, property) : haylen::core::Variant();
        return readResult;
    }

    void write(HaylenInstance target, std::uint32_t property, const haylen::core::Variant& value) override {
        calls.emplace_back("write");
        if (answers.write) {
            answers.write(target, property, value);
        }
    }

    [[nodiscard]] const haylen::core::Variant& invoke(HaylenInstance target, std::uint32_t method, std::span<const HaylenVariant> arguments) override {
        calls.emplace_back("invoke");
        invokeResult = answers.invoke ? answers.invoke(target, method, arguments) : haylen::core::Variant();
        return invokeResult;
    }

  private:
    haylen::core::Variant readResult;
    haylen::core::Variant invokeResult;
};

} // namespace haylen::test
