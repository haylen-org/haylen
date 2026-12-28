#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/content/ModuleCompiler.hpp"
#include "support/TestFiles.hpp"

namespace haylen::test {

// Compiles a module into its path and its text behind a mark, so the tests of the content format build releases with compiled modules and read back what the compiler wrote, without the language of the scripts.
class MarkingModuleCompiler final : public content::ModuleCompiler {
  public:
    [[nodiscard]] std::string getAbi() const override {
        return "marked-1";
    }

    [[nodiscard]] std::string_view getExtension() const noexcept override {
        return ".lua";
    }

    [[nodiscard]] std::vector<std::uint8_t> compile(std::string_view source, std::string_view path) const override {
        return TestFiles::bytes("compiled " + std::string(path) + ": " + std::string(source));
    }
};

} // namespace haylen::test
