#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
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

    // The trees of the GUIs on outputs, which a platform that holds elements in the windows of its outputs reads: whether it wants the tree of an output, and the changes of that tree. A platform whose screen reader reaches no window of an output, such as iOS and iPadOS, mirrors them instead, and then reads the tree of each output in the tree of the window, as one group after the elements of the window, while the mirror of `setOutputMirror` is on.
    struct OutputTrees {
        std::function<bool(std::uint32_t output)> wanted{};
        std::function<void(std::uint32_t output, const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes)> show{};
        bool mirrored = false;
    };

    // Serves the tree of the window through the functions of the screen reader, and the trees of outputs through `outputTrees` where the platform holds elements in their windows or mirrors them, so a platform without either never wants the tree of an output.
    AccessibilityService(Wanted wanted, Show show, Say say, LiveRegions liveRegions, OutputTrees outputTrees);

    [[nodiscard]] bool isWanted(std::uint32_t output) noexcept override;
    void update(const AccessibilityClient::Update& update) override;
    void announce(std::string_view text, AccessibilityClient::Live live) noexcept override;
    void setOutputMirror(const AccessibilityClient::OutputMirror& mirror) override;

    // The id of the group that holds the mirror of the tree of an output in the tree of the window.
    [[nodiscard]] static std::uint64_t getMirrorGroup(std::uint32_t output) noexcept {
        return kMirrorGroups | output;
    }

  private:
    // The ids of the groups of the mirror, which no element of a GUI takes, and their order after every element at the root of the window.
    static constexpr std::uint64_t kMirrorGroups = 0x6d6972726f720000ULL;
    static constexpr std::uint32_t kMirrorOrder = 0x80000000U;

    void showWindow(const AccessibilityElements::Changes& changes);
    void sayTold(const AccessibilityElements& tree, const AccessibilityElements::Changes& changes);
    void mirror(const AccessibilityClient::Update& update, const AccessibilityElements& tree);
    void applyMirror(std::span<const std::uint64_t> removed);
    [[nodiscard]] HaylenPlatformAccessibilityElement describeGroup(std::uint32_t output) const;
    [[nodiscard]] std::shared_ptr<AccessibilityElements>& getOutput(std::uint32_t output);

    Wanted wantsTree;
    Show showTree;
    Say sayText;
    LiveRegions regions;
    OutputTrees outputs;
    std::string told;
    std::shared_ptr<AccessibilityElements> elements = std::make_shared<AccessibilityElements>();
    std::vector<std::pair<std::uint32_t, std::shared_ptr<AccessibilityElements>>> outputElements;
    bool mirrorEnabled = true;
    std::string mirrorLabel;
    // The elements and the removed ids of the update of the window that mirrors an output, which the next mirror reuses.
    std::vector<HaylenPlatformAccessibilityElement> mirrored;
    std::vector<std::uint64_t> mirrorRemoved;
};

} // namespace haylen::platform
