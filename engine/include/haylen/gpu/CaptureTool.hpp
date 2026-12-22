// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `d2e59093199afe707d8247b1cee38881b1742d481c8110cf27ab873006862845`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// The tool of a graphics API that records the commands of frames into a capture file, which its debugger opens.
enum class CaptureTool : std::uint32_t {
    None,
    MetalFrameCapture,
    RenderDoc,
    Pix,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::CaptureTool> : EnumTable<haylen::gpu::CaptureTool> {
    static constexpr std::array<Entry, 4> kNames{{{"none", Value::None}, {"metalFrameCapture", Value::MetalFrameCapture}, {"renderDoc", Value::RenderDoc}, {"pix", Value::Pix}}};
};

} // namespace haylen::core
