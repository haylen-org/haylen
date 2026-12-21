#pragma once

#include <string>

#include "runtime/SystemObserver.hpp"

namespace haylen::platform::web {

// Follows one report of the system through the `HaylenDevice` of `platform/web/haylen-page.js`, which follows the browser for the report that the observer names from `observe` until `stop` and reports it at once and whenever it changes. On the page the first report reaches the process inside `observe`. In the Worker mode the page posts it to the worker, whose runtime hands it to the engine once the runtime runs. Each report that the browser gives has a class of its own that derives this one and turns what the page reports into the report of the process.
class SystemObserver : public platform::SystemObserver {
  public:
    void observe() override;
    void stop() override;

  protected:
    explicit SystemObserver(std::string value);

  private:
    std::string name;
};

} // namespace haylen::platform::web
