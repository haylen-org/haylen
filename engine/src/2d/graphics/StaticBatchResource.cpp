#include "2d/graphics/StaticBatchResource.hpp"

namespace haylen::graphics2d {

debug::ObjectCounter& StaticBatchResource::counter = *new debug::ObjectCounter("StaticSpriteBatch", debug::ObjectCounter::Kind::Native);

} // namespace haylen::graphics2d
