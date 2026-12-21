#include "modules/SnapshotsModule.hpp"

#include "core/SnapshotParts.hpp"
#include "core/SnapshotsBinding.hpp"

namespace haylen::lua::modules {

SnapshotsModule::SnapshotsModule() : parts(std::make_unique<core::SnapshotParts>()) {}

SnapshotsModule::~SnapshotsModule() = default;

void SnapshotsModule::install(haylen::core::Engine&, lua_State* L) {
    lua::core::SnapshotsBinding::install(L);
}

// The parts hold Lua values, so they leave the snapshots while the Lua state is still open.
void SnapshotsModule::stop(haylen::core::Engine&) {
    parts->clear();
}

core::SnapshotParts& SnapshotsModule::getParts() noexcept {
    return *parts;
}

} // namespace haylen::lua::modules
