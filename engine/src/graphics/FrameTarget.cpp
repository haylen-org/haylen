#include "haylen/graphics/FrameTarget.hpp"

#include <utility>

namespace haylen::graphics {

RenderGraph::Pass FrameTarget::addPass(std::string_view name, RenderGraph::Execute execute) {
    const RenderGraph::Pass added = graph->addPass(name, std::move(execute));
    image = graph->writeColor(added, image, {.load = gpu::Device::Load::Keep});
    return added;
}

} // namespace haylen::graphics
