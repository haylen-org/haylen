#include "gpu/AccessState.hpp"

namespace haylen::gpu {

AccessState::Barrier AccessState::read(Accesses access) noexcept {
    readers = readers | access;
    if (writer.isEmpty() || visible.contains(access)) {
        return {};
    }

    visible = visible | access;
    return {.before = writer, .after = access};
}

// The reads that saw the last write may still run, so the write waits for them as well as for the write itself.
AccessState::Barrier AccessState::write(Accesses access) noexcept {
    const Accesses earlier = writer | visible | readers;
    writer = access;
    visible = {};
    readers = {};
    if (earlier.isEmpty()) {
        return {};
    }

    return {.before = earlier, .after = access};
}

AccessState::Barrier AccessState::publish(Accesses reads) noexcept {
    if (writer.isEmpty() || visible.contains(reads)) {
        return {};
    }

    visible = visible | reads;
    return {.before = writer, .after = reads};
}

} // namespace haylen::gpu
