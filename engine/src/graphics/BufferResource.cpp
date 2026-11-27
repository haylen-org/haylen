#include "graphics/BufferResource.hpp"

namespace haylen::graphics {

debug::ObjectCounter& BufferResource::counter = *new debug::ObjectCounter("Buffer", debug::ObjectCounter::Kind::Native);

} // namespace haylen::graphics
