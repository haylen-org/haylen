#include "haylen/core/ExceptionText.hpp"

#include <filesystem>
#include <format>
#include <functional>
#include <memory>
#include <new>
#include <optional>
#include <typeinfo>
#include <variant>

namespace haylen::core {

std::string ExceptionText::describe(const std::exception& failure, std::string_view subject) {
    std::string translated = translate(failure);
    if (translated.empty()) {
        return failure.what();
    }

    return subject.empty() ? translated : std::format("{} {}", subject, translated);
}

std::string ExceptionText::translate(const std::exception& failure) {
    if (dynamic_cast<const std::bad_alloc*>(&failure) != nullptr) {
        return std::string(kNoMemory);
    }

    if (const auto* refused = dynamic_cast<const std::filesystem::filesystem_error*>(&failure)) {
        const std::u8string path = refused->path1().u8string();
        return std::format("The system did not let the app use \"{}\", with the reason \"{}\". Check that the device has free space and that the app may write there.", std::string(path.begin(), path.end()), refused->code().message());
    }

    const bool internal = dynamic_cast<const std::bad_optional_access*>(&failure) != nullptr || dynamic_cast<const std::bad_variant_access*>(&failure) != nullptr || dynamic_cast<const std::bad_function_call*>(&failure) != nullptr || dynamic_cast<const std::bad_weak_ptr*>(&failure) != nullptr || dynamic_cast<const std::bad_cast*>(&failure) != nullptr;
    return internal ? "An internal error stopped this work. Report it with the steps that led to it, unless it comes from C++ code of the app." : std::string();
}

} // namespace haylen::core
