#pragma once

#include <functional>
#include <string>
#include <utility>

#include "haylen/content/PackSource.hpp"
#include "haylen/content/PackSourceClient.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::content {

// A source of packs that a plugin of any language adds through `haylen.content.PackSources`, such as the native plugin of a store. It releases the source of the plugin as it ends.
class ContractPackSource final : public PackSource {
  public:
    ContractPackSource(PackSourceClient source, core::JobSystem& system, core::Lifetime holder) noexcept : client(source), jobs(system), owner(std::move(holder)) {}
    ~ContractPackSource() override;

    ContractPackSource(const ContractPackSource&) = delete;
    ContractPackSource& operator=(const ContractPackSource&) = delete;

    // A source that refuses the request or lets its callback go without an answer delivers nothing, as one that failed to deliver the pack does.
    void acquire(const std::string& pack, std::function<void(const Progress&)> progress, Delivery done) override;

  private:
    PackSourceClient client;
    core::JobSystem& jobs;
    // The service that added the source, after whose end no answer reaches the content manager.
    core::Lifetime owner;
};

} // namespace haylen::content
