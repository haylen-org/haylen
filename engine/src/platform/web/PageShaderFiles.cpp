#include "platform/web/PageShaderFiles.hpp"

#include <emscripten/emscripten.h>

#include <cstdlib>
#include <format>

#include "haylen/core/Json.hpp"
#include "io/Address.hpp"

// clang-format off
EM_JS(int, haylen_js_shader_file_state, (const char* name, const char* version), {
    return Module.haylenRuntime.shaderFiles.request(UTF8ToString(name), UTF8ToString(version));
});

EM_JS(double, haylen_js_shader_file_size, (const char* name), {
    return Module.haylenRuntime.shaderFiles.size(UTF8ToString(name));
});

EM_JS(void, haylen_js_shader_file_read, (const char* name, double offset, uint8_t* target, int size), {
    Module.haylenRuntime.shaderFiles.read(UTF8ToString(name), offset, target, size);
});

EM_JS(char*, haylen_js_shader_file_failure, (const char* name), {
    return stringToNewUTF8(JSON.stringify(Module.haylenRuntime.shaderFiles.failure(UTF8ToString(name))));
});

EM_JS(void, haylen_js_shader_files_forget_failures, (), {
    Module.haylenRuntime.shaderFiles.forgetFailures();
});
// clang-format on

namespace haylen::platform::web {

PageShaderFiles::State PageShaderFiles::request(const std::string& name, const std::string& version) {
    return static_cast<State>(haylen_js_shader_file_state(name.c_str(), version.c_str()));
}

std::uint64_t PageShaderFiles::getSize(const std::string& name) {
    return static_cast<std::uint64_t>(haylen_js_shader_file_size(name.c_str()));
}

void PageShaderFiles::read(const std::string& name, std::uint64_t offset, std::span<std::uint8_t> target) {
    haylen_js_shader_file_read(name.c_str(), static_cast<double>(offset), target.data(), static_cast<int>(target.size()));
}

std::string PageShaderFiles::describeFailure(const std::string& name) {
    char* text = haylen_js_shader_file_failure(name.c_str());
    const core::Json failure = core::Json::parse(text);
    std::free(text);
    return std::format("The shaders of 3D at \"{}\" did not download: {}.", io::Address::describe(failure.at("address").get<std::string>()), failure.at("reason").get<std::string>());
}

void PageShaderFiles::forgetFailures() {
    haylen_js_shader_files_forget_failures();
}

} // namespace haylen::platform::web
