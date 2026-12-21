// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `9714b67a611e53f35a17b500b1769dcd6bc52348b15e14301651e20213eee2b0`.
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
        bool ok{};
        std::string_view output{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenDebugConsoleResult toC(const Result& value) noexcept {
            HaylenDebugConsoleResult result{};
            result.header.type = HAYLEN_DEBUG_CONSOLE_RESULT_TYPE;
            result.header.next = value.next;
            result.ok = value.ok;
            result.output = core::ContractValues::toC(value.output);
            return result;
        }
        [[nodiscard]] static Result fromC(const HaylenDebugConsoleResult& value) noexcept {
            Result result;
            result.ok = value.ok;
            result.output = core::ContractValues::fromC(value.output);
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
        table->run(self, core::ContractValues::toC(line), &result);
        return ConsoleClient::Result::fromC(result);
    }

  private:
    const HaylenDebugConsoleTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::debug
