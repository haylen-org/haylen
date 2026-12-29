#include "gpu/support/SoftwareAdapter.hpp"

#include <windows.h>

#include <format>
#include <stdexcept>
#include <string>

#include "core/WideText.hpp"
#include "support/Environment.hpp"

namespace haylen::test {

void SoftwareAdapter::load() {
    const std::string path = Environment::get("HAYLEN_TEST_GPU_SOFTWARE_LIBRARY");
    if (path.empty()) {
        return;
    }

    static const HMODULE library = LoadLibraryW(core::WideText::toWide(path).c_str());
    if (library == nullptr) {
        throw std::runtime_error(std::format("Windows did not load the software adapter \"{}\", which \"HAYLEN_TEST_GPU_SOFTWARE_LIBRARY\" names.", path));
    }
}

} // namespace haylen::test
