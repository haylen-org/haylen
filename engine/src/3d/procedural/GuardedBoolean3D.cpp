#include "3d/procedural/GuardedBoolean3D.hpp"

namespace haylen::procedural3d {

void GuardedBoolean3D::combine(const Boolean3DClient::Solid& first, const Boolean3DClient::Solid& second, Boolean3DClient::Operation operation, HaylenSink points, HaylenSink faces) {
    calls.run([&] { client.combine(first, second, operation, points, faces); });
}

} // namespace haylen::procedural3d
