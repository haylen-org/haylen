#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/platform/AccessibilityProvider.hpp"
#include "platform/AccessibilityElements.hpp"

namespace haylen::platform {

// Provides `haylen.platform.Accessibility` for a platform from the functions of its screen reader, such as the accessibility of UIKit or AT-SPI on Linux. It keeps the elements of the updates and hands the screen reader what each update changed, which the screen reader reads from the elements, each in its place on the screen.
class AccessibilityService final : public AccessibilityProvider {
  public:
    using Wanted = std::function<bool()>;
    using Show = std::function<void(const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes)>;
    using Say = std::function<void(std::string_view text, bool interrupt)>;

    // Whether the screen reader tells the changes of live elements itself, or the service says them as announcements on a platform without live regions.
    enum class LiveRegions : std::uint8_t {
        Platform,
        Said,
    };

    // The trees of the GUIs on outputs, which a platform that holds elements in the windows of its outputs reads: whether it wants the tree of an output, and the changes of that tree.
    struct OutputTrees {
        std::function<bool(std::uint32_t output)> wanted;
        std::function<void(std::uint32_t output, const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes)> show;
    };

    // Serves the tree of the window through the functions of the screen reader, and the trees of outputs through `outputTrees` where the platform holds elements in their windows, so a platform without them never wants the tree of an output.
    AccessibilityService(Wanted wanted, Show show, Say say, LiveRegions liveRegions, OutputTrees outputTrees = {});

    [[nodiscard]] bool isWanted(std::uint32_t output) noexcept override;
    void update(const AccessibilityClient::Update& update) override;
    void announce(std::string_view text, AccessibilityClient::Live live) noexcept override;

  private:
    void sayTold(const AccessibilityElements& tree, const AccessibilityElements::Changes& changes);
    [[nodiscard]] std::shared_ptr<AccessibilityElements>& getOutput(std::uint32_t output);

    Wanted wantsTree;
    Show showTree;
    Say sayText;
    LiveRegions regions;
    OutputTrees outputs;
    std::string told;
    std::shared_ptr<AccessibilityElements> elements = std::make_shared<AccessibilityElements>();
    std::vector<std::pair<std::uint32_t, std::shared_ptr<AccessibilityElements>>> outputElements;
};

} // namespace haylen::platform
