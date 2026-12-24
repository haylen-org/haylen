#include "graphics/VectorImageResource.hpp"

#include <utility>

namespace haylen::graphics {

debug::ObjectCounter& VectorImageResource::counter = *new debug::ObjectCounter("VectorImage", debug::ObjectCounter::Kind::Native);
std::atomic<std::uint32_t> VectorImageResource::nextId{1};

VectorImageResource::VectorImageResource(std::unique_ptr<const VectorPicture> value) noexcept : picture(std::move(value)), size(picture->getSize()) {}

} // namespace haylen::graphics
