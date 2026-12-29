#include "gpu/ContractSurface.hpp"

#include <cstdint>

#include "gpu/DescriptionReader.hpp"
#include "gpu/LentGlContext.hpp"
#include "gpu/LentWindowTransactions.hpp"
#include "haylen/core/ContractEnums.hpp"

namespace haylen::gpu {

ContractSurface::ContractSurface(const GraphicsDeviceClient::Surface& value, const ContractSurface* before) {
    if (value.gl.isPresent()) {
        surface.gl = LentGlContext::find(value.gl);
        if (surface.gl == nullptr) {
            const bool same = before != nullptr && before->context && before->context->wraps(value.gl);
            context = same ? before->context : std::make_shared<ContractGlContext>(value.gl);
            surface.gl = context.get();
        }
    }

    if (value.transactions.isPresent()) {
        surface.transactions = LentWindowTransactions::find(value.transactions);
        if (surface.transactions == nullptr) {
            const bool same = before != nullptr && before->transactions && before->transactions->wraps(value.transactions);
            transactions = same ? before->transactions : std::make_shared<ContractWindowTransactions>(value.transactions);
            surface.transactions = transactions.get();
        }
    }

    surface.kind = core::ContractEnums::check(value.kind, "kind of a surface");
    surface.layer = reinterpret_cast<void*>(static_cast<std::uintptr_t>(value.layer));
    surface.window = reinterpret_cast<void*>(static_cast<std::uintptr_t>(value.window));
    surface.display = reinterpret_cast<void*>(static_cast<std::uintptr_t>(value.display));
    surface.canvas = value.canvas;
    surface.size = DescriptionReader::read(value.size);
    surface.sampleCount = value.sampleCount;
    surface.vsync = value.vsync;
    surface.transparent = value.transparent;
    surface.pacing = {.vm = reinterpret_cast<void*>(static_cast<std::uintptr_t>(value.pacingVm)), .activity = reinterpret_cast<void*>(static_cast<std::uintptr_t>(value.pacingActivity)), .refreshNanoseconds = value.refreshNanoseconds};
}

} // namespace haylen::gpu
