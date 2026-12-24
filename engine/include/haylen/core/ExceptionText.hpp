#pragma once

#include <exception>
#include <string>
#include <string_view>

namespace haylen::core {

// The text of an exception that reaches a person, such as in the error screen, the log or a rejected promise. The exceptions of the engine and of plugins hold a sentence of their own, which it returns as it is, and the ones of the standard library that hold only the name of their type or a text for programmers, such as a failed allocation or a refused folder, become a sentence that says what happened and what to do.
class ExceptionText final {
  public:
    // The sentence of a failed allocation, which the headers that engine parts of plugins compile in read without a function of the engine.
    static constexpr std::string_view kNoMemory = "The device has no memory left for this work. Load less at once, use smaller files or let go of what the app no longer needs.";

    ExceptionText() = delete;

    // The subject is the sentence that names what the failure stopped, such as `The asset "music/theme.ogg" did not load.`, which comes first when the exception itself names nothing.
    [[nodiscard]] static std::string describe(const std::exception& failure, std::string_view subject = {});

  private:
    // The sentence of an exception of the standard library that holds none, or an empty text for one that holds its own.
    [[nodiscard]] static std::string translate(const std::exception& failure);
};

} // namespace haylen::core
