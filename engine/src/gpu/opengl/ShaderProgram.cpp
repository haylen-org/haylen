#include "gpu/opengl/ShaderProgram.hpp"

#include <algorithm>
#include <cstring>
#include <exception>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "gpu/opengl/Conversions.hpp"
#include "haylen/core/ExceptionText.hpp"

namespace haylen::gpu::opengl {

ShaderProgram::ShaderProgram(Context& owner, const Device::ProgramDesc& desc, bool flips) : ShaderProgram(owner, desc, flips, 0) {
    if (!gl.getFeatures().externalTextures || desc.frames.empty()) {
        return;
    }

    const std::uint32_t variants = 1U << desc.frames.size();
    externals.reserve(variants - 1);
    for (std::uint32_t externalFrames = 1; externalFrames < variants; ++externalFrames) {
        externals.push_back(std::unique_ptr<ShaderProgram>(new ShaderProgram(owner, desc, flips, externalFrames)));
    }
}

ShaderProgram::ShaderProgram(Context& owner, const Device::ProgramDesc& desc, bool flips, std::uint32_t externalFrames) : context(owner), gl(owner.gl), state(owner.state), label(desc.label), storageBuffers(desc.storageBuffers.begin(), desc.storageBuffers.end()), storageImages(desc.storageImages.begin(), desc.storageImages.end()), flipsRows(flips && !desc.isCompute()), key(makeKey(desc, flipsRows, externalFrames)) {
    describeBlocks(desc);
    describeUnits(desc, externalFrames);
    for (const Device::FrameBinding& frame : desc.frames) {
        frames.push_back(static_cast<std::size_t>(frame.texture));
    }

    context.deletions.expect();
    if (restore()) {
        return;
    }

    compileStages(desc, externalFrames);
    link(desc);
}

ShaderProgram::~ShaderProgram() {
    if (context.isLost()) {
        return;
    }

    releaseStages();
    context.deletions.remove(name, progress != Progress::Compiling);
    state.forgetProgram(name);
}

void ShaderProgram::describeBlocks(const Device::ProgramDesc& desc) {
    namedBlocks.reserve(desc.blocks.size());
    for (const Device::BlockBinding& binding : desc.blocks) {
        const auto frame = std::ranges::find_if(desc.frames, [&binding](const Device::FrameBinding& read) { return read.planes && read.planes->conversion == binding.slot; });
        const std::optional<std::size_t> frameTexture = frame != desc.frames.end() ? std::optional(static_cast<std::size_t>(frame->texture)) : std::nullopt;
        namedBlocks.push_back({.block = {.slot = binding.slot, .size = binding.size, .active = false, .frame = frameTexture}, .glslName = std::string(binding.glslName)});
    }
}

void ShaderProgram::describeUnits(const Device::ProgramDesc& desc, std::uint32_t externalFrames) {
    namedUnits.reserve(desc.pairs.size());
    for (const Device::TexturePair& pair : desc.pairs) {
        const auto texture = std::ranges::find(desc.textures, pair.texture, &Device::TextureBinding::slot);
        const auto frame = std::ranges::find_if(desc.frames, [&pair](const Device::FrameBinding& read) { return read.planes && read.planes->chroma == pair.texture; });
        const int read = frame != desc.frames.end() ? frame->texture : pair.texture;
        const auto luma = std::ranges::find(desc.frames, pair.texture, &Device::FrameBinding::texture);
        const bool external = luma != desc.frames.end() && (externalFrames & (1U << (luma - desc.frames.begin()))) != 0;
        const Gl::Enum flat = texture->multisampled ? Gl::kTexture2dMultisample : Conversions::toTextureTarget(texture->type);
        const Gl::Enum target = external ? Gl::kTextureExternal : flat;
        namedUnits.push_back({.unit = {.texture = static_cast<std::size_t>(read), .sampler = static_cast<std::size_t>(pair.sampler), .target = target}, .glslName = std::string(pair.glslName)});
    }
}

// The turn of the rows and the frames of external textures change the code that the driver compiles, so both are part of the key.
PipelineKey ShaderProgram::makeKey(const Device::ProgramDesc& desc, bool flips, std::uint32_t externalFrames) noexcept {
    PipelineKey made = PipelineKey::ofProgram(desc);
    made.mix(static_cast<std::uint64_t>(flips));
    made.mix(static_cast<std::uint64_t>(externalFrames));
    return made;
}

// A driver may refuse code that it wrote, such as after an update that kept its version, and the program then compiles from its stages as in the first run.
bool ShaderProgram::restore() {
    if (!context.code || !context.code->isEnabled()) {
        return false;
    }

    CodeCache::Shared& shared = *context.code->getShared();
    const std::optional<CodeStore::Code> code = shared.store.find(key);
    if (!code) {
        return false;
    }

    name = gl.createProgram();
    gl.programBinary(name, code->format, code->bytes.data(), static_cast<Gl::Sizei>(code->bytes.size()));
    Gl::Int linked = 0;
    gl.getProgramiv(name, Gl::kLinkStatus, &linked);
    if (linked == 0) {
        shared.store.remove(key);
        gl.deleteProgram(name);
        name = 0;
        return false;
    }

    restored = true;
    shared.tally.record(true);
    return true;
}

// Keeps the code of a program that the driver linked for the next run of the app.
void ShaderProgram::keep() {
    if (!context.code) {
        return;
    }

    CodeCache::Shared& shared = *context.code->getShared();
    shared.tally.record(false);
    if (!context.code->isEnabled()) {
        return;
    }

    Gl::Int size = 0;
    gl.getProgramiv(name, Gl::kProgramBinaryLength, &size);
    if (size <= 0) {
        return;
    }

    CodeStore::Code code{.bytes = std::vector<std::byte>(static_cast<std::size_t>(size))};
    Gl::Sizei written = 0;
    gl.getProgramBinary(name, size, &written, &code.format, code.bytes.data());
    code.bytes.resize(static_cast<std::size_t>(std::clamp(written, 0, size)));
    if (!code.bytes.empty()) {
        shared.store.add(key, std::move(code));
    }
}

void ShaderProgram::compileStages(const Device::ProgramDesc& desc, std::uint32_t externalFrames) {
    stages.reserve(2);
    if (desc.isCompute()) {
        compile(Gl::kComputeShader, desc.compute.source);
        return;
    }

    const std::string externalVertex = externalFrames != 0 ? makeExternalStage(desc, Device::Stage::Vertex, externalFrames) : std::string();
    const std::string externalFragment = externalFrames != 0 ? makeExternalStage(desc, Device::Stage::Fragment, externalFrames) : std::string();
    const std::string_view vertex = externalFrames != 0 ? std::string_view(externalVertex) : desc.vertex.source;
    const std::string_view fragment = externalFrames != 0 ? std::string_view(externalFragment) : desc.fragment.source;
    if (!flipsRows) {
        compile(Gl::kVertexShader, vertex);
        compile(Gl::kFragmentShader, fragment);
        return;
    }

    const bool facing = readsFrontFacing(fragment);
    compile(Gl::kVertexShader, makeFlippingVertex(vertex, label, facing));
    if (facing) {
        compile(Gl::kFragmentShader, makeFacingFragment(fragment, label));
    } else {
        compile(Gl::kFragmentShader, fragment);
    }
}

void ShaderProgram::compile(Gl::Enum kind, std::string_view source) {
    const Gl::Uint shader = gl.createShader(kind);
    stages.push_back({.shader = shader, .kind = kind});
    const char* text = source.data();
    const auto length = static_cast<Gl::Int>(source.size());
    gl.shaderSource(shader, 1, &text, &length);
    gl.compileShader(shader);
}

// The attributes take the locations of the package by their names before the program links, since GLSL ES 3.0 places only vertex inputs that name a location. Nothing asks the driver for the result here, since the question waits for its compiler.
void ShaderProgram::link(const Device::ProgramDesc& desc) {
    name = gl.createProgram();
    for (const Stage& stage : stages) {
        gl.attachShader(name, stage.shader);
    }

    for (const Device::Attribute& attribute : desc.attributes) {
        gl.bindAttribLocation(name, static_cast<Gl::Uint>(attribute.location), std::string(attribute.name).c_str());
    }

    if (context.code && context.code->isEnabled()) {
        gl.programParameteri(name, Gl::kProgramBinaryRetrievableHint, 1);
    }

    gl.linkProgram(name);
}

bool ShaderProgram::isCompiled() const {
    if (progress != Progress::Compiling || !gl.getFeatures().completionStatus) {
        return true;
    }

    if (!restored) {
        Gl::Int completed = 0;
        gl.getProgramiv(name, Gl::kCompletionStatus, &completed);
        if (completed == 0) {
            return false;
        }
    }

    return std::ranges::all_of(externals, &ShaderProgram::isCompiled);
}

void ShaderProgram::finish() {
    if (progress == Progress::Ready) {
        return;
    }

    if (progress == Progress::Failed) {
        throw std::runtime_error(failure);
    }

    try {
        if (!restored) {
            checkLink();
            keep();
        }

        readBlocks();
        readUnits();
        readFlip();
        std::ranges::for_each(externals, &ShaderProgram::finish);
    } catch (const std::exception& error) {
        progress = Progress::Failed;
        failure = core::ExceptionText::describe(error);
        releaseStages();
        throw;
    }

    progress = Progress::Ready;
    releaseStages();
}

// A stage that did not compile keeps the program from linking, and its log says why where the log of the link only says that a stage is missing.
void ShaderProgram::checkLink() const {
    Gl::Int linked = 0;
    gl.getProgramiv(name, Gl::kLinkStatus, &linked);
    if (linked != 0) {
        return;
    }

    checkStages();
    Gl::Int size = 0;
    gl.getProgramiv(name, Gl::kInfoLogLength, &size);
    std::string log(static_cast<std::size_t>(std::max(size, 1)), '\0');
    gl.getProgramInfoLog(name, static_cast<Gl::Sizei>(log.size()), nullptr, log.data());
    log.resize(std::strlen(log.c_str()));
    throw std::runtime_error(std::format("The program \"{}\" did not link: {}", label, log));
}

void ShaderProgram::checkStages() const {
    for (const Stage& stage : stages) {
        Gl::Int compiled = 0;
        gl.getShaderiv(stage.shader, Gl::kCompileStatus, &compiled);
        if (compiled != 0) {
            continue;
        }

        Gl::Int size = 0;
        gl.getShaderiv(stage.shader, Gl::kInfoLogLength, &size);
        std::string log(static_cast<std::size_t>(std::max(size, 1)), '\0');
        gl.getShaderInfoLog(stage.shader, static_cast<Gl::Sizei>(log.size()), nullptr, log.data());
        log.resize(std::strlen(log.c_str()));
        throw std::runtime_error(std::format("The {} stage of the program \"{}\" did not compile: {}", getStageName(stage.kind), label, log));
    }
}

void ShaderProgram::releaseStages() noexcept {
    for (const Stage& stage : stages) {
        gl.detachShader(name, stage.shader);
        gl.deleteShader(stage.shader);
    }

    stages.clear();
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

// The shader compiler reads a stream frame only through the function of the frame, whose arguments are the coordinates and the samplers of its first plane and of its chroma. The driver hands the colors of an external texture converted, at its one level, so the function gives them as they are. The extension follows the version line, before any declaration.
std::string ShaderProgram::makeExternalStage(const Device::ProgramDesc& desc, Device::Stage stage, std::uint32_t externalFrames) {
    const std::string_view source = stage == Device::Stage::Vertex ? desc.vertex.source : desc.fragment.source;
    const std::size_t versionEnd = source.find('\n');
    if (!source.starts_with("#version") || versionEnd == std::string_view::npos) {
        throw std::runtime_error(std::format("The {} stage of the program \"{}\" does not start with its version line.", stage == Device::Stage::Vertex ? "vertex" : "fragment", desc.label));
    }

    std::string text;
    text.reserve(source.size() + 256);
    text.append(source.substr(0, versionEnd + 1));
    text.append("#extension GL_OES_EGL_image_external_essl3 : require\n");
    text.append(source.substr(versionEnd + 1));
    for (const Device::TexturePair& pair : desc.pairs) {
        const auto frame = std::ranges::find(desc.frames, pair.texture, &Device::FrameBinding::texture);
        const bool external = frame != desc.frames.end() && frame->stage == stage && (externalFrames & (1U << (frame - desc.frames.begin()))) != 0;
        if (external) {
            replaceFrame(text, pair.glslName, desc.label);
        }
    }

    return text;
}

// The function of a frame becomes a definition of the preprocessor of the same name and parameters, so every call reads the external texture where the code declares it. A function never takes an external texture as a parameter, which the compilers of some drivers break on. The sampler of a frame is named after the frame and the sampler of the source, so the function of the frame is the one with the longest name that the name of the sampler starts with, and a second sampler of the same frame finds the definition in its place.
void ShaderProgram::replaceFrame(std::string& text, std::string_view sampler, std::string_view label) {
    const std::string flat = std::format("sampler2D {};", sampler);
    const std::size_t declaration = text.find(flat);
    if (declaration == std::string::npos) {
        return;
    }

    text.replace(declaration, flat.size(), std::format("samplerExternalOES {};", sampler));
    std::string frame;
    for (std::size_t found = text.find(kFrameFunction); found != std::string::npos; found = text.find(kFrameFunction, found + 1)) {
        const std::size_t start = found + kFrameFunction.size();
        const std::string named = text.substr(start, text.find('(', start) - start);
        if (sampler.starts_with(named + "_") && named.size() > frame.size()) {
            frame = named;
        }
    }

    const std::string definition = std::format("#define {}{}(haylen_uv, haylen_colors, haylen_chroma) texture(haylen_colors, haylen_uv)\n", kFrameFunction, frame);
    if (text.find(definition) != std::string::npos) {
        return;
    }

    const std::size_t function = text.find(std::format("vec4 {}{}(", kFrameFunction, frame));
    const std::size_t end = text.find("\n}\n", function);
    if (frame.empty() || function == std::string::npos || end == std::string::npos) {
        throw std::runtime_error(std::format("The program \"{}\" reads the stream frame of the sampler \"{}\" in code that this version of Haylen does not know. Run the app with \"haylen app run\", which compiles its shaders again.", label, sampler));
    }

    text.replace(function, end + 3 - function, definition);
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

// Each block takes the binding point of its slot, where the device binds the range of the buffer that holds its bytes.
void ShaderProgram::readBlocks() {
    blocks.reserve(namedBlocks.size());
    for (const NamedBlock& named : namedBlocks) {
        const Gl::Uint index = gl.getUniformBlockIndex(name, named.glslName.c_str());
        Block& block = blocks.emplace_back(named.block);
        block.active = index != Gl::kInvalidIndex;
        if (block.active) {
            gl.uniformBlockBinding(name, index, static_cast<Gl::Uint>(block.slot));
        }
    }
}

void ShaderProgram::readUnits() {
    state.useProgram(name);
    units.reserve(namedUnits.size());
    for (const NamedUnit& named : namedUnits) {
        gl.uniform1i(gl.getUniformLocation(name, named.glslName.c_str()), static_cast<Gl::Int>(units.size()));
        units.push_back(named.unit);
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
