#pragma once

#include <exception>
#include <new>
#include <string>
#include <string_view>

#include <haylen/contract/HaylenContract.h>

namespace native_demo_plugin {

// The plain conversions and the answers of failures that every table of the engine part shares, so no exception of the plugin crosses into the engine.
class Contract final {
  public:
    [[nodiscard]] static HaylenString text(std::string_view value) noexcept {
        return {value.data(), value.size()};
    }

    [[nodiscard]] static std::string_view view(HaylenString value) noexcept {
        return {value.data, value.size};
    }

    static HaylenResult fail(HaylenError* error, HaylenResult result, std::string_view message) noexcept;

    // The place where a call of the engine writes the sentence of its failure, which lives as long as the message.
    [[nodiscard]] static HaylenError into(std::string& message) noexcept;

    // Throws `std::runtime_error` with the message when a call of the engine failed.
    static void require(HaylenResult result, const std::string& message);

    // Runs a function of a table and answers what it throws as the failure of the call.
    template <typename Function> static HaylenResult guard(HaylenError* error, Function&& function) noexcept {
        try {
            return function();
        } catch (const std::bad_alloc&) {
            return fail(error, HAYLEN_RESULT_OUT_OF_MEMORY, "The engine part of \"native-demo\" ran out of memory.");
        } catch (const std::exception& failure) {
            return fail(error, HAYLEN_RESULT_FAILED, failure.what());
        }
    }

  private:
    static void keep(void* user, HaylenString message, HaylenString data);
};

} // namespace native_demo_plugin
