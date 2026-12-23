#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <string_view>

#include "haylen/debug/Inspector.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/RenderGraph.hpp"

namespace haylen::debug {

// The root `frame` of the inspector: the passes that the last frame ran on the GPU in their order, each with what it did with its images, and the render graph of the frame with its passes, which name the pass of the device that runs them, and its images. It shows the frame and edits nothing.
class FrameInspector final : public Inspector::Root {
  public:
    static constexpr std::string_view kName = "frame";

    // The composer must outlive the root.
    explicit FrameInspector(const graphics::FrameComposer& frameComposer) noexcept : composer(frameComposer) {}

    void summarize(std::string& value) override;
    void list(std::span<const std::string> path, Inspector::Listing& listing) override;
    void set(std::span<const std::string> path, std::string_view text) override;

  private:
    using PassInfo = graphics::FrameComposer::PassInfo;
    using Graph = graphics::RenderGraph::Description;

    static constexpr std::string_view kPasses = "passes";
    static constexpr std::string_view kGraph = "renderGraph";
    static constexpr std::string_view kImages = "images";

    static void listPasses(std::span<const PassInfo> passes, Inspector::Writer& entries);
    static void listPass(const PassInfo& pass, Inspector::Writer& entries);

    // Lists the values under the keys of a path after `renderGraph`, and returns `false` for keys that lead nowhere.
    [[nodiscard]] static bool listGraph(const Graph& graph, std::span<const std::string> keys, Inspector::Writer& entries);
    static void listGraphPasses(const Graph& graph, Inspector::Writer& entries);
    static void listGraphImages(const Graph& graph, Inspector::Writer& entries);
    static void listGraphImage(const Graph::ImageInfo& image, Inspector::Writer& entries);

    static void addText(Inspector::Writer& entries, std::string_view key, std::string_view text);
    static void addCount(Inspector::Writer& entries, std::string_view key, std::size_t count, std::string_view unit = {});
    static void addFlag(Inspector::Writer& entries, std::string_view key, bool value);
    static void addAttachment(Inspector::Writer& entries, std::string_view key, const PassInfo::Attachment& attachment);

    // Adds an entry under its place in a list, which counts from 1.
    static Inspector::Entry& addPlace(Inspector::Writer& entries, std::size_t place, std::string_view type, bool expandable);

    const graphics::FrameComposer& composer;
};

} // namespace haylen::debug
