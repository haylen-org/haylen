#include "2d/graphics/StaticBatchResource2D.hpp"

namespace haylen::graphics2d {

debug::ObjectCounter& StaticBatchResource2D::counter = *new debug::ObjectCounter("StaticSpriteBatch", debug::ObjectCounter::Kind::Native);

} // namespace haylen::graphics2d
