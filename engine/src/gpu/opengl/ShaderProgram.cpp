#include "gpu/opengl/ShaderProgram.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <format>
#include <stdexcept>
#include <string>

#include "gpu/opengl/Conversions.hpp"

namespace haylen::gpu::opengl {

ShaderProgram::ShaderProgram(Context& owner, const Device::ProgramDesc& desc, bool flips) : context(owner), gl(owner.gl), state(owner.state), storageBuffers(desc.storageBuffers.begin(), desc.storageBuffers.end()), storageImages(desc.storageImages.begin(), desc.storageImages.end()), flipsRows(flips && !desc.isCompute()) {
    if (desc.isCompute()) {
        linkCompute(desc);
    } else {
        linkRender(desc);
    }

    try {
        readBlocks(desc);
        readUnits(desc);
        readFlip();
    } catch (...) {
        gl.deleteProgram(name);
        state.forgetProgram(name);
        throw;
    }
}

ShaderProgram::~ShaderProgram() {
    if (context.isLost()) {
        return;
    }

    gl.deleteProgram(name);
    state.forgetProgram(name);
}

void ShaderProgram::linkRender(const Device::ProgramDesc& desc) {
    const bool facing = flipsRows && readsFrontFacing(desc.fragment.source);
    const std::string flipping = flipsRows ? makeFlippingVertex(desc.vertex.source, desc.label, facing) : std::string();
    const std::string facingFragment = facing ? makeFacingFragment(desc.fragment.source, desc.label) : std::string();
    const Gl::Uint vertex = compile(Gl::kVertexShader, flipsRows ? std::string_view(flipping) : desc.vertex.source, desc.label);
    Gl::Uint fragment = 0;
    try {
        fragment = compile(Gl::kFragmentShader, facing ? std::string_view(facingFragment) : desc.fragment.source, desc.label);
        link(desc, std::array{vertex, fragment});
    } catch (...) {
        gl.deleteShader(vertex);
        gl.deleteShader(fragment);
        throw;
    }

    gl.deleteShader(vertex);
    gl.deleteShader(fragment);
}

void ShaderProgram::linkCompute(const Device::ProgramDesc& desc) {
    const Gl::Uint compute = compile(Gl::kComputeShader, desc.compute.source, desc.label);
    try {
        link(desc, std::array{compute});
    } catch (...) {
        gl.deleteShader(compute);
        throw;
    }

    gl.deleteShader(compute);
}

// The vertex stage runs the code of the package under another name and then turns the position it wrote upside down by the sign of a uniform of its own, as the driver layers that bring the origin of other graphics APIs to OpenGL do. The name of the code is a definition of the preprocessor that follows the version line, so it reaches the entry point wherever the code declares it, and it belongs to this device alone, so it never meets a function of the shader library, such as `haylen_vertex_main` of the materials. For a fragment stage that reads which face it draws, the vertex stage also hands it the sign of the turn in a flat varying.
std::string ShaderProgram::makeFlippingVertex(std::string_view source, std::string_view label, bool carriesFacing) {
    const std::size_t versionEnd = source.find('\n');
    if (!source.starts_with("#version") || versionEnd == std::string_view::npos) {
        throw std::runtime_error(std::format("The vertex stage of the program \"{}\" does not start with its version line.", label));
    }

    const std::string_view version = source.substr(0, versionEnd + 1);
    const std::string_view code = source.substr(versionEnd + 1);
    std::string text;
    text.reserve(source.size() + 192);
    text.append(version);
    text.append("#define main haylen_opengl_vertex_entry\n");
    text.append(code);
    text.append("\n#undef main\n"
                "uniform highp float haylen_flip_y;\n");
    if (carriesFacing) {
        text.append("flat out highp float haylen_facing_flip;\n");
    }

    text.append("void main() {\n"
                "    haylen_opengl_vertex_entry();\n"
                "    gl_Position.y *= haylen_flip_y;\n");
    if (carriesFacing) {
        text.append("    haylen_facing_flip = haylen_flip_y;\n");
    }

    text.append("}\n");
    return text;
}

// The fragment stage of a program that flips rows sees the winding of every triangle turned over while its rows flip, so it reads which face it draws through the sign of the turn, which the vertex stage hands it in a flat varying. This holds whatever the driver does with the winding of the front faces, which the state of the device leaves as the pipeline says, and adds no uniform to the fragment stage, whose uniforms some drivers count after the registers of its uniform blocks. The varying follows the version line and the extensions, which come before any declaration.
std::string ShaderProgram::makeFacingFragment(std::string_view source, std::string_view label) {
    std::size_t headerEnd = source.find('\n');
    if (!source.starts_with("#version") || headerEnd == std::string_view::npos) {
        throw std::runtime_error(std::format("The fragment stage of the program \"{}\" does not start with its version line.", label));
    }

    while (source.substr(headerEnd + 1).starts_with("#extension")) {
        const std::size_t lineEnd = source.find('\n', headerEnd + 1);
        if (lineEnd == std::string_view::npos) {
            break;
        }
        headerEnd = lineEnd;
    }

    std::string text;
    text.reserve(source.size() + 256);
    text.append(source.substr(0, headerEnd + 1));
    text.append("flat in highp float haylen_facing_flip;\n");

    std::size_t from = headerEnd + 1;
    for (std::size_t found = source.find(kFacing, from); found != std::string_view::npos; found = source.find(kFacing, from)) {
        const std::size_t end = found + kFacing.size();
        const bool whole = !isIdentifierCharacter(source, found - 1) && !isIdentifierCharacter(source, end);
        text.append(source.substr(from, found - from));
        text.append(whole ? "(gl_FrontFacing == (haylen_facing_flip > 0.0))" : kFacing);
        from = end;
    }

    text.append(source.substr(from));
    return text;
}

bool ShaderProgram::readsFrontFacing(std::string_view source) noexcept {
    return source.find(kFacing) != std::string_view::npos;
}

bool ShaderProgram::isIdentifierCharacter(std::string_view source, std::size_t index) noexcept {
    if (index >= source.size()) {
        return false;
    }

    const char character = source[index];
    return character == '_' || (character >= '0' && character <= '9') || (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
}

Gl::Uint ShaderProgram::compile(Gl::Enum stage, std::string_view source, std::string_view label) {
    const Gl::Uint shader = gl.createShader(stage);
    const char* text = source.data();
    const auto length = static_cast<Gl::Int>(source.size());
    gl.shaderSource(shader, 1, &text, &length);
    gl.compileShader(shader);

    Gl::Int compiled = 0;
    gl.getShaderiv(shader, Gl::kCompileStatus, &compiled);
    if (compiled != 0) {
        return shader;
    }

    Gl::Int size = 0;
    gl.getShaderiv(shader, Gl::kInfoLogLength, &size);
    std::string log(static_cast<std::size_t>(std::max(size, 1)), '\0');
    gl.getShaderInfoLog(shader, static_cast<Gl::Sizei>(log.size()), nullptr, log.data());
    gl.deleteShader(shader);
    log.resize(std::strlen(log.c_str()));
    throw std::runtime_error(std::format("The {} stage of the program \"{}\" did not compile: {}", getStageName(stage), label, log));
}

std::string_view ShaderProgram::getStageName(Gl::Enum stage) noexcept {
    switch (stage) {
    case Gl::kVertexShader:
        return "vertex";
    case Gl::kFragmentShader:
        return "fragment";
    default:
        return "compute";
    }
}

// The attributes take the locations of the package by their names before the program links, since GLSL ES 3.0 places only vertex inputs that name a location.
void ShaderProgram::link(const Device::ProgramDesc& desc, std::span<const Gl::Uint> stages) {
    name = gl.createProgram();
    for (const Gl::Uint stage : stages) {
        gl.attachShader(name, stage);
    }

    for (const Device::Attribute& attribute : desc.attributes) {
        gl.bindAttribLocation(name, static_cast<Gl::Uint>(attribute.location), std::string(attribute.name).c_str());
    }

    gl.linkProgram(name);
    for (const Gl::Uint stage : stages) {
        gl.detachShader(name, stage);
    }

    Gl::Int linked = 0;
    gl.getProgramiv(name, Gl::kLinkStatus, &linked);
    if (linked != 0) {
        return;
    }

    Gl::Int size = 0;
    gl.getProgramiv(name, Gl::kInfoLogLength, &size);
    std::string log(static_cast<std::size_t>(std::max(size, 1)), '\0');
    gl.getProgramInfoLog(name, static_cast<Gl::Sizei>(log.size()), nullptr, log.data());
    gl.deleteProgram(name);
    log.resize(std::strlen(log.c_str()));
    throw std::runtime_error(std::format("The program \"{}\" did not link: {}", desc.label, log));
}

// Each block takes the binding point of its slot, where the device binds the range of the buffer that holds its bytes.
void ShaderProgram::readBlocks(const Device::ProgramDesc& desc) {
    blocks.reserve(desc.blocks.size());
    for (const Device::BlockBinding& binding : desc.blocks) {
        const Gl::Uint index = gl.getUniformBlockIndex(name, std::string(binding.glslName).c_str());
        const bool active = index != Gl::kInvalidIndex;
        if (active) {
            gl.uniformBlockBinding(name, index, static_cast<Gl::Uint>(binding.slot));
        }

        const auto frame = std::ranges::find_if(desc.frames, [&binding](const Device::FrameBinding& read) { return read.planes && read.planes->conversion == binding.slot; });
        const std::optional<std::size_t> frameTexture = frame != desc.frames.end() ? std::optional(static_cast<std::size_t>(frame->texture)) : std::nullopt;
        blocks.push_back({.slot = binding.slot, .size = binding.size, .active = active, .frame = frameTexture});
    }
}

void ShaderProgram::readUnits(const Device::ProgramDesc& desc) {
    state.useProgram(name);
    units.reserve(desc.pairs.size());
    for (const Device::TexturePair& pair : desc.pairs) {
        const auto texture = std::ranges::find(desc.textures, pair.texture, &Device::TextureBinding::slot);
        const auto frame = std::ranges::find_if(desc.frames, [&pair](const Device::FrameBinding& read) { return read.planes && read.planes->chroma == pair.texture; });
        const int read = frame != desc.frames.end() ? frame->texture : pair.texture;
        gl.uniform1i(gl.getUniformLocation(name, std::string(pair.glslName).c_str()), static_cast<Gl::Int>(units.size()));
        units.push_back({.texture = static_cast<std::size_t>(read), .sampler = static_cast<std::size_t>(pair.sampler), .target = texture->multisampled ? Gl::kTexture2dMultisample : Conversions::toTextureTarget(texture->type)});
    }
}

// A program that flips rows starts upright, with the sign of its uniform at 1.
void ShaderProgram::readFlip() {
    if (!flipsRows) {
        return;
    }

    flipLocation = gl.getUniformLocation(name, "haylen_flip_y");
    gl.uniform1f(flipLocation, 1.0F);
    flipped = false;
}

void ShaderProgram::setFlipped(bool value) {
    if (!flipsRows || flipped == value) {
        return;
    }

    flipped = value;
    gl.uniform1f(flipLocation, flipped ? -1.0F : 1.0F);
}

const ShaderProgram::Block* ShaderProgram::findBlock(int slot) const noexcept {
    const auto found = std::ranges::find(blocks, slot, &Block::slot);
    return found == blocks.end() ? nullptr : &*found;
}

} // namespace haylen::gpu::opengl
