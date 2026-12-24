#include "FieldBackend.hpp"

#include "FieldMesh.hpp"

namespace consumer_field_plugin {

FieldBackend::FieldBackend() : Backend2DProvider(this) {}

std::string_view FieldBackend::getName() noexcept {
    return "consumer-field";
}

haylen::navigation2d::NavigationCapabilities2D FieldBackend::getCapabilities() noexcept {
    return {};
}

// The engine owns the mesh from here on and gives it back through `release`.
haylen::navigation2d::NavMesh2DClient FieldBackend::bake(const haylen::navigation2d::NavGeometry2D&, const haylen::navigation2d::BakeSettings2D& settings) {
    return std::make_unique<FieldMesh>(settings, living).release()->getClient();
}

} // namespace consumer_field_plugin
