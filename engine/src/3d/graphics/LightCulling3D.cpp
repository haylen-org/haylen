#include "3d/graphics/LightCulling3D.hpp"

#include <algorithm>
#include <span>
#include <string>
#include <vector>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"

namespace haylen::graphics3d {

LightCulling3D::LightCulling3D(graphics::Device& graphics, const graphics::Shader& shader, std::uint32_t lightBudget) : device(graphics), count(graphics, shader, "clusters3d_count"), scan(graphics, shader, "clusters3d_scan"), fill(graphics, shader, "clusters3d_fill") {
    const std::size_t boxBytes = static_cast<std::size_t>(std::max<std::uint32_t>(lightBudget, 1)) * 2 * sizeof(std::uint32_t);
    params = device.createBuffer(sizeof(std::array<std::int32_t, 4>), {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-clusters3d-params", .announcesLoss = false});
    boxes = device.createBuffer(boxBytes, {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-clusters3d-boxes", .announcesLoss = false});
}

// Every program is asked, so the three compile side by side.
bool LightCulling3D::isReady() const {
    const std::array<bool, 3> ready{count.isReady(device), scan.isReady(device), fill.isReady(device)};
    return ready[0] && ready[1] && ready[2];
}

// The count clears the list and counts the lights of each cluster, the scan places the lists after the table in the order of the clusters, and the fill writes each list, so the three run in that order in the compute pass of the frame.
void LightCulling3D::dispatch(graphics::FrameComposer& composer, const LightClusters3D& clusters, const graphics::Buffer& words) {
    const std::span<const std::uint32_t> planned = clusters.getBoxes();
    const std::array<std::int32_t, 4> counts{static_cast<std::int32_t>(planned.size() / 2), clusters.getListWords(), 0, 0};
    device.writeBuffer(params, 0, std::as_bytes(std::span(counts)));
    if (!planned.empty()) {
        device.writeBuffer(boxes, 0, std::as_bytes(planned));
    }

    composer.dispatch(count, bind(count, words, kCellGroups));
    composer.dispatch(scan, bind(scan, words, 1));
    composer.dispatch(fill, bind(fill, words, kCellGroups));
}

// Each binding takes its buffer by its name, since the compiler leaves out of a program the bindings that its stage never reads.
graphics::ComputeProgram::Dispatch LightCulling3D::bind(const graphics::ComputeProgram& program, const graphics::Buffer& words, int groups) const {
    graphics::ComputeProgram::Dispatch made;
    made.groups = {groups, 1, 1};
    const std::vector<graphics::ComputeProgram::Binding>& bindings = program.getBindings(device);
    for (std::size_t place = 0; place < bindings.size(); ++place) {
        const std::string& name = bindings[place].name;
        if (name == "clusters3d_params") {
            made.resources[place].buffer = params;
        } else if (name == "clusters3d_boxes") {
            made.resources[place].buffer = boxes;
        } else if (name == "clusters3d_words") {
            made.resources[place].buffer = words;
        }
    }

    return made;
}

} // namespace haylen::graphics3d
