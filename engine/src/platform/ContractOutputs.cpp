#include "platform/ContractOutputs.hpp"

#include <cstdint>
#include <string>

namespace haylen::platform {

// The handles cross the contract as numbers, which hold a pointer of every platform.
GpuSurface ContractOutputs::write(const gpu::Surface& surface) noexcept {
    static_assert(static_cast<GpuSurfaceKind>(gpu::Surface::Kind::MetalLayer) == GpuSurfaceKind::MetalLayer && static_cast<GpuSurfaceKind>(gpu::Surface::Kind::DirectComposition) == GpuSurfaceKind::DirectComposition && static_cast<GpuSurfaceKind>(gpu::Surface::Kind::WebCanvas) == GpuSurfaceKind::WebCanvas);
    static_assert(static_cast<GpuSurfaceKind>(gpu::Surface::Kind::Gl) == GpuSurfaceKind::Gl && static_cast<GpuSurfaceKind>(gpu::Surface::Kind::Port) == GpuSurfaceKind::Port);
    return {
        .kind = static_cast<GpuSurfaceKind>(surface.kind),
        .layer = toHandle(surface.layer),
        .window = toHandle(surface.window),
        .display = toHandle(surface.display),
        .canvas = surface.canvas,
        .gl = toHandle(surface.gl),
        .width = surface.size.width,
        .height = surface.size.height,
        .windowWidth = surface.size.windowWidth,
        .windowHeight = surface.size.windowHeight,
        .sampleCount = surface.sampleCount,
        .vsync = surface.vsync,
        .transparent = surface.transparent,
    };
}

gpu::Surface ContractOutputs::read(const GpuSurface& surface) noexcept {
    return {
        .kind = static_cast<gpu::Surface::Kind>(surface.kind),
        .layer = toPointer(surface.layer),
        .window = toPointer(surface.window),
        .display = toPointer(surface.display),
        .canvas = surface.canvas,
        .gl = static_cast<gpu::GlContext*>(toPointer(surface.gl)),
        .size = {.width = surface.width, .height = surface.height, .windowWidth = surface.windowWidth, .windowHeight = surface.windowHeight},
        .sampleCount = surface.sampleCount,
        .vsync = surface.vsync,
        .transparent = surface.transparent,
    };
}

OutputsClient::Options ContractOutputs::write(const Output::Options& options) noexcept {
    return {.fullscreen = options.fullscreen, .size = options.size, .title = options.title, .clearColor = options.clearColor};
}

Output::Options ContractOutputs::read(const OutputsClient::Options& options) {
    return {.fullscreen = options.fullscreen, .size = options.size, .title = std::string(options.title), .clearColor = options.clearColor};
}

OutputsClient::Report ContractOutputs::write(const OutputReport& report) noexcept {
    static_assert(static_cast<OutputsClient::Ending>(Output::Ending::App) == OutputsClient::Ending::App && static_cast<OutputsClient::Ending>(Output::Ending::Person) == OutputsClient::Ending::Person);
    static_assert(static_cast<OutputsClient::Ending>(Output::Ending::Disconnected) == OutputsClient::Ending::Disconnected && static_cast<OutputsClient::Ending>(Output::Ending::Unsupported) == OutputsClient::Ending::Unsupported);
    OutputsClient::Report written{.ended = report.ending.has_value(), .reason = report.reason, .shown = report.surface.has_value(), .scale = report.scale, .placed = report.placed};
    if (report.ending) {
        written.ending = static_cast<OutputsClient::Ending>(*report.ending);
    }

    if (report.surface) {
        written.surface = write(*report.surface);
    }

    return written;
}

OutputReport ContractOutputs::read(const OutputsClient::Report& report) {
    OutputReport kept{.reason = std::string(report.reason), .scale = report.scale, .placed = report.placed};
    if (report.ended) {
        kept.ending = static_cast<Output::Ending>(report.ending);
    }

    if (report.shown) {
        kept.surface = read(report.surface);
    }

    return kept;
}

std::uint64_t ContractOutputs::toHandle(const void* pointer) noexcept {
    return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(pointer));
}

void* ContractOutputs::toPointer(std::uint64_t handle) noexcept {
    return reinterpret_cast<void*>(static_cast<std::uintptr_t>(handle));
}

} // namespace haylen::platform
