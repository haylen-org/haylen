#include "support/MaterialShaders.hpp"

#include <Poco/Environment.h>
#include <Poco/Pipe.h>
#include <Poco/PipeStream.h>
#include <Poco/Process.h>
#include <Poco/StreamCopier.h>

#include <format>
#include <memory>
#include <stdexcept>

#include "graphics/ShaderPackage.hpp"
#include "graphics/ShaderPackageWriter.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"

namespace haylen::test {

// Compiles the material `source` with `haylen app shaders`, the way apps compile theirs, with the shader compiler of the build. The tooling of the checkout runs through uv, which starts without a shell, so no shell reinterprets the quotes of the paths. It runs in the environment that the configure step of the tests synced, without syncing it again, so the test programs that ctest runs at once never write into that environment together. The compiler reaches the tooling through the environment of the test program, which the command inherits whole, since a launch that names variables gives the command only those on Windows, without the home folder that the tooling reads. A command that fails throws its exit status and everything it printed.
std::vector<std::uint8_t> MaterialShaders::compile(const std::string& name, const char* source) {
    const TemporaryDirectory app;
    app.write("haylen.json", R"({"name": "Shaders", "identifier": "com.haylen.app.shaders", "version": "1.0.0"})");
    app.write("content/shaders/" + name + ".glsl", source);
    Poco::Environment::set("HAYLEN_SHADER_COMPILER", TestPaths::getShaderCompiler().string());

    const std::vector<std::string> arguments{"run", "--project", TestPaths::getToolingRoot().string(), "--frozen", "--no-sync", "haylen", "app", "shaders", app.getPath().string()};
    Poco::Pipe output;
    const Poco::ProcessHandle command = Poco::Process::launch(TestPaths::getUv().string(), arguments, nullptr, &output, &output);
    Poco::PipeInputStream stream(output);
    std::string printed;
    Poco::StreamCopier::copyToString(stream, printed);
    const int status = command.wait();
    if (status != 0) {
        throw std::runtime_error(std::format("The command \"haylen app shaders\" failed with the exit status {} and printed:\n{}", status, printed));
    }

    return TestFiles::read(app.getPath() / "content" / "shaders" / (name + ".shader"));
}

std::vector<std::uint8_t> MaterialShaders::withGrownLibraryBlock(const std::vector<std::uint8_t>& package, const std::string& block, std::uint32_t bytes) {
    const std::shared_ptr<const graphics::ShaderPackage> read = graphics::ShaderPackage::read(package);
    graphics::ShaderPackageWriter::Contents contents = graphics::ShaderPackageWriter::keep(*read, [](const graphics::ShaderPackage::Program&) { return true; });
    for (graphics::ShaderPackage::Layout& layout : contents.layouts) {
        for (graphics::ShaderPackage::Block& declared : layout.blocks) {
            declared.size += declared.name == block ? bytes : 0U;
        }
    }

    return graphics::ShaderPackageWriter::write(contents);
}

// The tint material is compiled once for every test that needs it.
const std::vector<std::uint8_t>& MaterialShaders::tint() {
    static const std::vector<std::uint8_t> compiled = compile("tint", kTintSource);
    return compiled;
}

// The soft tone mapping is compiled once for every test that needs it.
const std::vector<std::uint8_t>& MaterialShaders::softTone() {
    static const std::vector<std::uint8_t> compiled = compile("soft", TestFiles::readText(TestPaths::getData() / "shaders" / "soft-tone.glsl").c_str());
    return compiled;
}

// The raw pattern is compiled once for every test that needs it.
const std::vector<std::uint8_t>& MaterialShaders::rawPattern() {
    static const std::vector<std::uint8_t> compiled = compile("pattern", TestFiles::readText(TestPaths::getData() / "shaders" / "raw-pattern.glsl").c_str());
    return compiled;
}

// The post scanlines are compiled once for every test that needs them.
const std::vector<std::uint8_t>& MaterialShaders::postScanlines() {
    static const std::vector<std::uint8_t> compiled = compile("scanlines", TestFiles::readText(TestPaths::getData() / "shaders" / "post-scanlines.glsl").c_str());
    return compiled;
}

} // namespace haylen::test
