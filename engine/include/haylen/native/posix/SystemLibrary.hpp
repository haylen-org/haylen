#pragma once

#include <dlfcn.h>

#include <initializer_list>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace haylen::native {

// A library of the system that a native part opens while the app runs, so the app builds without it and starts on a system that lacks it. The function `find` fills the pointers of its functions, those of the libraries that it links among them.
// The code of the library stays in the process until it ends, since such libraries keep threads and callbacks of their own.
class SystemLibrary final {
  public:
    // Opens the library `name`, or else the first of the `others` that the system holds, such as the one of an older distribution with the same functions.
    explicit SystemLibrary(const char* name, std::initializer_list<const char*> others = {}) {
        open(name);
        for (const char* const other : others) {
            if (handle == nullptr) {
                open(other);
            }
        }

        if (handle == nullptr) {
            missing.emplace_back(name);
        }
    }

    // Points `function` at the function of this name, or at nothing where the library lacks it.
    template <typename Function> void find(Function*& function, const char* name) {
        static_assert(std::is_function_v<Function>, "A system library gives pointers to functions.");
        function = handle != nullptr ? reinterpret_cast<Function*>(dlsym(handle.get(), name)) : nullptr;
        if (handle != nullptr && function == nullptr) {
            missing.emplace_back(name);
        }
    }

    // Whether the system holds the library and every function that `find` looked for.
    [[nodiscard]] bool isComplete() const noexcept {
        return missing.empty();
    }

    // What the system lacks, for the `missing` of an answer `unsupported`: the library by its first name, or the functions that the one that opened does not have.
    [[nodiscard]] const std::vector<std::string>& getMissing() const noexcept {
        return missing;
    }

    // Why each name that did not open failed, in the words of the system, one line for each.
    [[nodiscard]] const std::string& getFailure() const noexcept {
        return failure;
    }

  private:
    struct Close {
        void operator()(void* library) const noexcept {
            dlclose(library);
        }
    };

    void open(const char* name) {
        handle.reset(dlopen(name, RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE));
        if (handle != nullptr) {
            return;
        }

        const char* const reason = dlerror();
        failure += (failure.empty() ? "" : "\n") + std::string(reason != nullptr ? reason : name);
    }

    std::unique_ptr<void, Close> handle;
    std::vector<std::string> missing;
    std::string failure;
};

} // namespace haylen::native
