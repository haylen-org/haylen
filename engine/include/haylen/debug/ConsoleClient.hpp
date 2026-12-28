// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `76c9de32de3311fb0c37583c5ff90f6bc5e23ddc72713df6b519e0a567626f1e`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenDebug.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::debug {

// The client of the service `haylen.debug.Console`, which calls the table of its provider. The developer console, which runs the commands of the engine, the plugins and the app from a line of text, such as `gold 50` or `say "Hello there"`, for the terminal of the development server, the web page and the app.
class ConsoleClient final {
  public:
    // What a line of the console did.
    struct Result {
        static constexpr std::uint64_t kType = HAYLEN_DEBUG_CONSOLE_RESULT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.debug.Console.Result";

        bool ok{};
        std::string_view output{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenDebugConsoleResult toC(const Result& value) noexcept {
            HaylenDebugConsoleResult result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.ok = value.ok;
            result.output = haylen::core::ContractValues::toC(value.output);
            return result;
        }
        [[nodiscard]] static Result fromC(const HaylenDebugConsoleResult& value) noexcept {
            Result result;
            result.ok = value.ok;
            result.output = haylen::core::ContractValues::fromC(value.output);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.debug.Console";

    ConsoleClient() = default;
    explicit ConsoleClient(HaylenObject object) noexcept : table(static_cast<const HaylenDebugConsoleTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] ConsoleClient::Result run(std::string_view line) const noexcept {
        HaylenDebugConsoleResult result{};
        table->run(self, haylen::core::ContractValues::toC(line), &result);
        return ConsoleClient::Result::fromC(result);
    }

  private:
    const HaylenDebugConsoleTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::debug
