#pragma once

#include <memory>
#include <string_view>

#include "haylen/platform/NoticesProvider.hpp"
#include "runtime/web/Page.hpp"

namespace haylen::platform::web {

// Provides `haylen.platform.Notices` from the folder `licenses` of the site, whose files the page downloads as the app asks for them.
class Notices final : public NoticesProvider {
  public:
    explicit Notices(std::shared_ptr<Page> owningPage);

    void read(std::string_view file, HaylenCallback contents) override;

  private:
    std::shared_ptr<Page> page;
};

} // namespace haylen::platform::web
