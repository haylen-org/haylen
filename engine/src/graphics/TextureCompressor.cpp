#include "graphics/TextureCompressor.hpp"

#include <algorithm>
#include <exception>
#include <format>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "core/EmbeddedFiles.hpp"
#include "gpu/ImageInfo.hpp"
#include "graphics/DeviceState.hpp"
#include "graphics/TextureReads.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics {

const TextureCompressor::Encoder* TextureCompressor::findEncoder(gpu::Device::PixelFormat format) noexcept {
    const auto found = std::ranges::find(kEncoders, gpu::ImageInfo::getEncoded(format), &Encoder::format);
    return found == kEncoders.end() ? nullptr : &*found;
}

std::span<const gpu::Device::PixelFormat> TextureCompressor::getFormats(gpu::Device::PixelFormat source, bool alpha) noexcept {
    switch (source) {
    case gpu::Device::PixelFormat::Rg11B10Float:
    case gpu::Device::PixelFormat::Rgba16Float:
    case gpu::Device::PixelFormat::Rgba32Float:
        return kLightFormats;
    case gpu::Device::PixelFormat::R8:
    case gpu::Device::PixelFormat::R16Float:
    case gpu::Device::PixelFormat::R32Float:
        return kChannelFormats;
    case gpu::Device::PixelFormat::Rg8:
    case gpu::Device::PixelFormat::Rg16Float:
    case gpu::Device::PixelFormat::Rg32Float:
        return kPairFormats;
    default:
        return alpha ? std::span<const gpu::Device::PixelFormat>(kAlphaFormats) : std::span<const gpu::Device::PixelFormat>(kColorFormats);
    }
}

gpu::Device::PixelFormat TextureCompressor::getCopyFormat(gpu::Device::PixelFormat source) noexcept {
    const bool bytes = gpu::ImageInfo::fitsBytes(source) && !gpu::ImageInfo::isSrgb(source);
    return bytes ? gpu::Device::PixelFormat::Rgba8 : gpu::Device::PixelFormat::Rgba16Float;
}

int TextureCompressor::countBlocks(int pixels) noexcept {
    return (pixels + kBlockSide - 1) / kBlockSide;
}

std::optional<bool> TextureCompressor::asksMipmaps(const TextureCompression& options) noexcept {
    return options.sampling ? options.sampling->mipmaps : std::nullopt;
}

int TextureCompressor::getMipLevels(const Texture& source, const TextureCompression& options) noexcept {
    if (options.target.isValid()) {
        return options.target.getMipLevels();
    }

    return asksMipmaps(options).value_or(true) ? source.getMipLevels() : 1;
}

void TextureCompressor::checkSource(const Texture& source, const TextureCompression& options) {
    if (!source.isValid()) {
        throw std::invalid_argument("A compression needs a valid texture.");
    }

    const gpu::Device::PixelFormat format = source.getFormat();
    if (gpu::ImageInfo::isDepth(format) || gpu::ImageInfo::isCompressed(format)) {
        throw std::invalid_argument(std::format("A compression takes a texture of colors or values that are not compressed, not one of the format \"{}\".", core::EnumNames<gpu::Device::PixelFormat>::name(format)));
    }

    if (source.getType() == gpu::Device::TextureType::Volume) {
        throw std::invalid_argument("The blocks of a compressed texture hold no slices of a volume. Compress a flat texture, an array or a cube.");
    }

    if (source.getResource()->isStreamed()) {
        throw std::invalid_argument(std::format("The texture \"{}\" streams its levels from its file, so it holds only some of them. Compress its file when the app is built, with the \"textures\" of \"haylen.json\".", source.getLabel()));
    }

    if (source.getWidth() % kBlockSide != 0 || source.getHeight() % kBlockSide != 0) {
        throw std::invalid_argument(std::format("A compressed texture holds whole blocks of {} by {} pixels, so the sides of its source are multiples of {}, not {} by {}.", kBlockSide, kBlockSide, kBlockSide, source.getWidth(), source.getHeight()));
    }

    const gpu::Device::ImageDesc shape{.type = source.getType(), .width = source.getWidth(), .height = source.getHeight(), .layers = source.getLayers(), .format = format};
    if (!options.target.isValid() && asksMipmaps(options).value_or(false) && source.getMipLevels() < 2 && gpu::ImageInfo::getMaxMipLevels(shape) > 1) {
        throw std::invalid_argument("A compression keeps the mipmaps of its source, and this texture has none. Make the texture with \"mipmaps\" set to true.");
    }

    if (options.format && findEncoder(*options.format) == nullptr) {
        throw std::invalid_argument(std::format("A compression encodes the formats \"bc1\", \"bc3\", \"bc4\", \"bc5\", \"bc6hUfloat\", \"bc7\", \"etc2Rgb8\", \"etc2Rgba8\", \"eacR11\", \"eacRg11\" and \"astc4x4\", not \"{}\".", core::EnumNames<gpu::Device::PixelFormat>::name(*options.format)));
    }
}

void TextureCompressor::checkTarget(const Texture& source, const TextureCompression& options) {
    const Texture& target = options.target;
    if (!target.isValid()) {
        return;
    }

    if (!target.getResource()->takesBlocks()) {
        throw std::invalid_argument("The target of a compression is a texture that a compression made before, whose blocks it replaces.");
    }

    if (options.sampling) {
        throw std::invalid_argument("The target of a compression keeps its sampling and its mipmaps, so leave the options of the texture out or compress into a new one.");
    }

    if (options.format && gpu::ImageInfo::getEncoded(*options.format) != gpu::ImageInfo::getEncoded(target.getFormat())) {
        throw std::invalid_argument(std::format("The target of a compression keeps its format \"{}\", so leave the \"format\" out or compress into a new texture.", core::EnumNames<gpu::Device::PixelFormat>::name(target.getFormat())));
    }

    const bool same = target.getType() == source.getType() && target.getWidth() == source.getWidth() && target.getHeight() == source.getHeight() && target.getLayers() == source.getLayers();
    if (!same || target.getMipLevels() > source.getMipLevels()) {
        throw std::invalid_argument(std::format("The target of a compression has the kind, the size and the layers of its source and no more mip levels than it, and this one is {} by {} pixels with {} layers and {} mip levels for a source of {} by {} pixels with {} layers and {} mip levels.", target.getWidth(), target.getHeight(), target.getLayers(), target.getMipLevels(), source.getWidth(), source.getHeight(), source.getLayers(), source.getMipLevels()));
    }
}

TextureCompression::Support TextureCompressor::getSupport(const Texture& source, const TextureCompression& options, const gpu::Device::Capabilities& capabilities) {
    checkSource(source, options);
    checkTarget(source, options);
    if (!capabilities.compute) {
        return {.reason = "The graphics API of this device runs no compute programs, which compress textures. Sample the texture as it is, or ship it compressed with the app."};
    }

    std::span<const gpu::Device::PixelFormat> formats = getFormats(source.getFormat(), options.alpha);
    if (options.target.isValid()) {
        formats = std::span(&findEncoder(options.target.getFormat())->format, 1);
    } else if (options.format) {
        formats = std::span(&findEncoder(*options.format)->format, 1);
    }

    const std::string_view sourceName = core::EnumNames<gpu::Device::PixelFormat>::name(source.getFormat());
    const auto found = std::ranges::find_if(formats, [&capabilities](gpu::Device::PixelFormat format) { return capabilities.getFormat(format).blockCopies; });
    if (found == formats.end()) {
        if (options.format) {
            return {.reason = std::format("This device takes no blocks of the format \"{}\" from its GPU. Leave the \"format\" out to take the best one of the device.", core::EnumNames<gpu::Device::PixelFormat>::name(*options.format))};
        }

        return {.reason = std::format("This device takes no blocks from its GPU in a format that suits a texture of the format \"{}\". Sample the texture as it is.", sourceName)};
    }

    if (!capabilities.getFormat(getCopyFormat(source.getFormat())).render) {
        return {.reason = std::format("This device draws into no images of half floats, which the pixels of the format \"{}\" pass through before they are compressed. Sample the texture as it is.", sourceName)};
    }

    std::size_t bytes = 0;
    static_cast<void>(layOut(source, *found, getMipLevels(source, options), bytes));
    if (bytes > capabilities.maxStorageBufferSize) {
        return {.reason = std::format("The blocks of this texture take {} bytes at once, and the storage buffers of this device hold at most {}. Compress it in smaller textures.", bytes, capabilities.maxStorageBufferSize)};
    }

    if (options.target.isValid()) {
        return {.format = options.target.getFormat()};
    }

    const bool decodes = gpu::ImageInfo::isSrgb(source.getFormat()) || (options.format && gpu::ImageInfo::isSrgb(*options.format));
    return {.format = decodes ? gpu::ImageInfo::getDecoded(*found) : *found};
}

std::vector<TextureCompressor::Region> TextureCompressor::layOut(const Texture& source, gpu::Device::PixelFormat format, int mipLevels, std::size_t& bytes) {
    bytes = 0;
    std::vector<Region> regions;
    regions.reserve(static_cast<std::size_t>(source.getLayers()) * static_cast<std::size_t>(mipLevels));
    for (int layer = 0; layer < source.getLayers(); ++layer) {
        for (int level = 0; level < mipLevels; ++level) {
            const Region region{.layer = layer, .level = level, .width = std::max(1, source.getWidth() >> level), .height = std::max(1, source.getHeight() >> level), .offset = bytes};
            const std::size_t size = gpu::ImageInfo::getBlockCopyBytes(format, region.width, region.height);
            bytes += (size + gpu::Device::kBlockOffsetAlignment - 1) / gpu::Device::kBlockOffsetAlignment * gpu::Device::kBlockOffsetAlignment;
            regions.push_back(region);
        }
    }

    return regions;
}

// The code of the encoder decodes from here on, so its blocks wait less for its pipeline.
void TextureCompressor::compress(Device& device, const Texture& source, const Texture& target, bool alpha, Device::CompressCallback done, core::Lifetime owner) {
    if (!shader) {
        shader = Shader::parse(core::EmbeddedFiles::getCompressionShader(), "compression");
    }

    const Encoder* encoder = findEncoder(target.getFormat());
    shader->request(device, encoder->program);
    const bool curved = gpu::ImageInfo::isSrgb(source.getFormat()) && gpu::ImageInfo::isSrgb(target.getFormat());
    jobs.push_back({.source = source, .target = target, .encoder = encoder, .done = std::move(done), .owner = std::move(owner), .premultiplied = source.getResource()->isPremultiplied(), .curved = curved, .alpha = encoder->alpha && alpha});
}

void TextureCompressor::draw(Device& device, DeviceState& state, TextureReads& reads) {
    std::erase_if(jobs, [](const Job& job) { return job.owner.isEnded(); });
    for (Job& job : jobs) {
        try {
            advance(device, reads, job);
        } catch (const std::exception& error) {
            job.error = core::ExceptionText::describe(error);
        }
    }

    settle([](const Job& job) { return !job.error.empty(); });
    if (jobs.empty()) {
        return;
    }

    plan();
    encode(device);
    for (Job& job : jobs) {
        if (job.region == job.regions.size()) {
            copy(state, job);
        }
    }

    settle([](const Job& job) { return job.region == job.regions.size(); });
}

void TextureCompressor::settle(bool (*isSettled)(const Job&)) {
    const auto settled = std::ranges::stable_partition(jobs, [isSettled](const Job& job) { return !isSettled(job); });
    std::ranges::move(settled, std::back_inserter(finished));
    jobs.erase(settled.begin(), settled.end());
}

void TextureCompressor::advance(Device& device, TextureReads& reads, Job& job) {
    if (job.source.isValid()) {
        begin(device, reads, job);
    }

    if (!job.pipeline.isValid() && job.program->isReady(device)) {
        job.pipeline = job.program->getPipeline(device);
    }
}

// The source is let go of once its pixels are in the images of the job, so it may change or go while the frames encode them.
void TextureCompressor::begin(Device& device, TextureReads& reads, Job& job) {
    const Texture& source = job.source;
    std::size_t bytes = 0;
    const int mipLevels = job.target.getMipLevels();
    job.regions = layOut(source, job.target.getFormat(), mipLevels, bytes);
    job.program.emplace(device, *shader, job.encoder->program);
    job.blocks = device.makeBuffer({.size = bytes, .usage = {.storage = true, .copySource = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-texture-blocks"}, false);
    if (!paramsBuffer.isValid()) {
        paramsBuffer = device.makeBuffer({.size = kFrameRuns * sizeof(Params), .usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Stream, .label = "haylen-texture-compression"}, false);
    }

    const gpu::Device::PixelFormat format = getCopyFormat(source.getFormat());
    for (int layer = 0; layer < source.getLayers(); ++layer) {
        job.layers.push_back(device.makeImage({.width = source.getWidth(), .height = source.getHeight(), .mipLevels = mipLevels, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-texture-compression"}, false));
    }

    for (const Region& region : job.regions) {
        reads.copyLayer(device, source, {.mipLevel = region.level, .layer = region.layer}, job.layers[static_cast<std::size_t>(region.layer)].get(), format);
    }

    job.source = {};
}

void TextureCompressor::plan() {
    runs.clear();
    params.clear();
    int budget = kFrameBlocks;
    for (Job& job : jobs) {
        if (!job.pipeline.isValid()) {
            continue;
        }

        while (job.region < job.regions.size()) {
            const Region& region = job.regions[job.region];
            const int across = countBlocks(region.width);
            const int down = countBlocks(region.height);
            const int most = runs.empty() ? std::max(kGroup, budget / across) : budget / across;
            const int rows = most >= down - job.row ? down - job.row : most / kGroup * kGroup;
            if (rows == 0 || runs.size() == kFrameRuns) {
                return;
            }

            const std::size_t rowWords = gpu::ImageInfo::getBlockRowPitch(job.target.getFormat(), region.width) / sizeof(std::uint32_t);
            const std::size_t blockWords = gpu::ImageInfo::getBlock(job.target.getFormat()).bytes / sizeof(std::uint32_t);
            const std::size_t first = region.offset / sizeof(std::uint32_t);
            params.push_back({.level = {region.level, region.width, region.height, static_cast<std::int32_t>(blockWords)}, .blocks = {across, down, static_cast<std::int32_t>(first), static_cast<std::int32_t>(rowWords)}, .modes = {job.premultiplied ? 1 : 0, job.curved ? 1 : 0, job.alpha ? 1 : 0, job.row}});
            runs.push_back({.job = &job, .layer = region.layer, .groupsX = (across + kGroup - 1) / kGroup, .groupsY = (rows + kGroup - 1) / kGroup});
            budget -= rows * across;
            job.row += rows;
            if (job.row == down) {
                ++job.region;
                job.row = 0;
            }
        }
    }
}

void TextureCompressor::encode(Device& device) {
    if (runs.empty()) {
        return;
    }

    gpu::Device& gpu = device.getGpu();
    gpu.writeBuffer(paramsBuffer.get(), 0, std::as_bytes(std::span(params)));
    const gpu::Device::Sampler sampler = device.getSampler({.filter = Texture::Filter::Nearest, .mipmaps = true});
    gpu.beginComputePass("haylen-texture-compression");
    for (std::size_t index = 0; index < runs.size(); ++index) {
        const Run& run = runs[index];
        gpu::Device::ComputeBindings bindings;
        bindings.uniformBuffers[kParamsSlot] = {.buffer = paramsBuffer.get(), .offset = index * sizeof(Params)};
        bindings.storageBuffers[kTargetSlot] = run.job->blocks.get();
        bindings.textures[kImageSlot] = run.job->layers[static_cast<std::size_t>(run.layer)].get();
        bindings.samplers[kSamplerSlot] = sampler;
        gpu.applyComputePipeline(run.job->pipeline);
        gpu.applyComputeBindings(bindings);
        gpu.dispatch(run.groupsX, run.groupsY, 1);
    }

    gpu.endComputePass();
}

// The blocks of every level reach the texture in one frame, which counts as a change of its pixels.
void TextureCompressor::copy(DeviceState& state, Job& job) {
    TextureResource& target = *job.target.getResource();
    for (const Region& region : job.regions) {
        state.gpu->copyBlocks(job.blocks.get(), region.offset, target.getImage(), region.level, region.layer);
    }

    ++target.revision;
    state.noteWritten(target.getImage());
}

// The list is taken first, since a callback may ask for another compression, and a callback that fails keeps no other from its answer.
void TextureCompressor::finish() {
    core::FailureList failures;
    for (Job& job : std::exchange(finished, {})) {
        std::optional<Texture> made = job.error.empty() ? std::optional<Texture>(std::move(job.target)) : std::nullopt;
        failures.attempt([&job, &made] { job.done(std::move(made), job.error); });
    }

    failures.raise();
}

void TextureCompressor::failAll(const std::string& reason, core::FailureList& failures) {
    std::vector<Job> failed = std::exchange(finished, {});
    std::ranges::move(std::exchange(jobs, {}), std::back_inserter(failed));
    for (Job& job : failed) {
        failures.attempt([&job, &reason] { job.done(std::nullopt, reason); });
    }
}

void TextureCompressor::cancel() noexcept {
    jobs.clear();
    finished.clear();
}

void TextureCompressor::clear() noexcept {
    cancel();
    paramsBuffer.reset();
    shader.reset();
}

} // namespace haylen::graphics
