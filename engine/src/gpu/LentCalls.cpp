#include "gpu/LentCalls.hpp"

#include <format>
#include <string>

#include "haylen/core/ContractError.hpp"

namespace haylen::gpu {

std::string_view LentCalls::describe(ContractError::Rule rule) noexcept {
    using Rule = ContractError::Rule;
    switch (rule) {
    case Rule::MissingObject:
        return "The call names an object of the GPU that is gone or that this device never made. Name one that still exists, and make your objects again after another device replaced a lost one.";
    case Rule::Buffer:
        return "The options describe a buffer that the GPU device does not make. Give it a size and a usage, give an immutable buffer its data, keep \"uniform\" apart from the other usages of draws and the copies apart from a stream buffer, and read the limits of storage buffers in \"getCapabilities\".";
    case Rule::Image:
        return "The options describe an image that the GPU device does not make. Give it a width, a height, a depth or layers, mip levels and samples of 1 or more, and check its format with \"getFormatSupport\" and its size with \"getCapabilities\".";
    case Rule::View:
        return "The options describe a view that the GPU device does not make. View an image of one sample that is no view itself, and name mip levels and layers that the image has.";
    case Rule::Mipmaps:
        return "The call \"generateMipmaps\" takes a dynamic image, a render target or a storage image of more than one mip level and one sample, whose format generates mip levels, and it runs between passes. Check the format with \"getFormatSupport\".";
    case Rule::Sampler:
        return "The options describe a sampler that the GPU device does not make. Give it a \"maxAnisotropy\" of 1, or of more with every filter \"linear\", and a \"minLod\" from 0 to its \"maxLod\".";
    case Rule::Program:
        return "The options describe a program that the GPU device does not run. Give it the code of each of its stages in the language that \"getLanguage\" answers, and the slots that the reflection of its shader package lists.";
    case Rule::Pipeline:
        return "The options describe a pipeline that the GPU device does not make. Give it a program of its kind, vertex buffers that hold every attribute the program reads, and color and depth formats that \"getFormatSupport\" says render.";
    case Rule::PassOrder:
        return "The call runs in the wrong place among the passes. Begin a pass, a compute pass or a bundle only while none is open, end the one that you began, and draw or dispatch only inside its own kind of pass.";
    case Rule::PassAttachments:
        return "The pass and its attachments, or the pass and the pipeline that draws in it, do not fit together. Give the attachments of a pass one size and one count of samples, name each image once, and draw with pipelines made for the formats, the samples and the views of the pass.";
    case Rule::PipelineState:
        return "The draw or the dispatch lacks something that its program reads. Apply the pipeline first, and then its bindings and each of its uniform blocks, again after every pipeline and every native scope.";
    case Rule::PipelineCompile:
        return "The pipeline still compiles or failed to compile. Draw with it once \"getPipelineState\" answers \"ready\".";
    case Rule::Bindings:
        return "The bindings do not fit the program of the pipeline. Give each slot that the program reads a buffer, an image or a sampler of its type that still exists, and name nothing that the same pass draws into or that the same dispatch writes.";
    case Rule::Uniforms:
        return "The uniforms do not fit the program of the pipeline. Give \"applyUniforms\" a slot that the program has and as many bytes as its block holds, and feed each block by uniforms or by a uniform buffer, not by both.";
    case Rule::Draw:
        return "The draw reaches past its buffers or counts below 0. Keep its vertices, indices, instances and arguments inside the buffers that the bindings name.";
    case Rule::Bundle:
        return "The call does not belong to a bundle. Record only pipelines, bindings and draws in it, name attachments that a pass of this device draws into, and bind no buffer whose bytes move from frame to frame.";
    case Rule::Dispatch:
        return "The dispatch does not run on this GPU device. Check \"compute\" and \"maxWorkgroupCount\" of \"getCapabilities\", and keep the arguments of an indirect dispatch inside a buffer that the dispatch does not write.";
    case Rule::BufferWrite:
        return "The buffer does not take this write or this copy. Write between passes, inside the buffer and in multiples of 4 bytes, copy between two buffers whose usages allow it, and write each part of a stream buffer once in a frame before a pass binds it.";
    case Rule::ImageWrite:
        return "The image does not take this write. Write between passes into a dynamic image, inside one of its mip levels and layers and with the bytes of the whole region, and use \"copyBlocks\" for a block compressed format.";
    case Rule::Readback:
        return "The device cannot read this back. Read a render target of one sample or a buffer that is a copy source, inside its size, between passes and in a frame after the one that wrote it.";
    case Rule::Surface:
        return "The surface does not take this call. Name a surface that is attached, give it a size above 0 that is no larger than its window, and draw everything of one surface before the passes of the next one.";
    case Rule::DebugGroup:
        return "The debug groups do not nest. Give each group a name, and pop it in the same pass, or between passes, where you pushed it.";
    case Rule::Capture:
        return "The capture of the GPU is out of order. Begin a capture while none records, and end the one that records.";
    case Rule::Context:
        return "The surface brings another OpenGL context than the one that the GPU device made its objects in. Hand the device the drawables of one context.";
    case Rule::NativeScope:
        return "The native scope breaks the rules of the GPU device. A scope begins between passes or inside a pass, outside a bundle, a compute pass and another scope, names each image or buffer once and none inside a pass, and ends once with each of its uses.";
    case Rule::Query:
        return "The occlusion query is out of order. Begin it in a pass that names its queries, run each query of the set once in a frame, and end it before the pass ends and before the next one begins.";
    case Rule::Tiles:
        return "The tiles do not fit the sparse image or its pool. Check \"sparseImages\" of \"getCapabilities\", ask \"getTileLayout\" for the tiles of the image, bind each one once and before the writes and the passes of the frame, and bind no more than the pool holds.";
    case Rule::KeptHandle:
        return "The handle to keep belongs to an object that still exists. Keep only the handles of a device that was lost, each for one object.";
    }

    return {};
}

void LentCalls::refuse(const ContractError& error) {
    std::string message(describe(error.getRule()));
    if (!error.getResource().empty()) {
        message += std::format(" The call reached \"{}\"", error.getResource());
        message += error.getPass().empty() ? std::string(".") : std::format(" in the pass \"{}\".", error.getPass());
    }

    throw core::ContractError(error.getRule() == ContractError::Rule::MissingObject ? HAYLEN_RESULT_STALE : HAYLEN_RESULT_INVALID, std::move(message));
}

} // namespace haylen::gpu
