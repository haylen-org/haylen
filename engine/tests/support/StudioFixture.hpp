#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "StudioPlugin.h"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::test {

// A running app with the plugin `c-studio`, which is written in C and adds one entry to each registry of what text, images and editors show, and with the files that its entries name.
class StudioFixture final : public EngineFixture {
  public:
    StudioFixture() : EngineFixture(files(), nullptr, {.appPlugins = {{.id = "c-studio", .entry = &haylen_plugin_c_studio}}}) {}

    // Ends the owner of everything that the plugin added.
    void retire() {
        const HaylenObject studio = engine().findObject(core::Names::intern(TEST_STUDIO_SERVICE));
        static_cast<const TestStudioTable*>(studio.table)->retire(studio.self);
    }

  private:
    [[nodiscard]] static std::map<std::string, std::string> files() {
        const std::vector<std::uint8_t> badge = TestFiles::pngImage(32, 8, 0xFFFFFFFFU);
        return {
            {"content/studio/badge.png", {badge.begin(), badge.end()}},
            {"content/studio/logo.badge", "BADGE"},
            {"content/studio/empty.badge", "BADGELESS"},
            {"content/studio/logo.svg", R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 6 4"><rect width="6" height="4" fill="#0000FF"/></svg>)"},
        };
    }
};

} // namespace haylen::test
