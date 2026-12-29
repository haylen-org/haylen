#include "gpu/LentSurface.hpp"

#include <cstdint>

#include "gpu/DescriptionWriter.hpp"

namespace haylen::gpu {

LentSurface::LentSurface(const Surface& value, const LentSurface* before) {
    if (value.gl != nullptr) {
        const bool same = before != nullptr && LentGlContext::find(before->surface.gl) == value.gl;
        context = same ? before->context : std::make_shared<LentGlContext>(*value.gl);
        surface.gl = context->getClient();
    }

    if (value.transactions != nullptr) {
        const bool same = before != nullptr && LentWindowTransactions::find(before->surface.transactions) == value.transactions;
        transactions = same ? before->transactions : std::make_shared<LentWindowTransactions>(*value.transactions);
        surface.transactions = transactions->getClient();
    }

    surface.kind = value.kind;
    surface.layer = reinterpret_cast<std::uintptr_t>(value.layer);
    surface.window = reinterpret_cast<std::uintptr_t>(value.window);
    surface.display = reinterpret_cast<std::uintptr_t>(value.display);
    surface.canvas = value.canvas;
    surface.size = DescriptionWriter::write(value.size);
    surface.sampleCount = value.sampleCount;
    surface.vsync = value.vsync;
    surface.transparent = value.transparent;
    surface.pacingVm = reinterpret_cast<std::uintptr_t>(value.pacing.vm);
    surface.pacingActivity = reinterpret_cast<std::uintptr_t>(value.pacing.activity);
    surface.refreshNanoseconds = value.pacing.refreshNanoseconds;
}

} // namespace haylen::gpu
