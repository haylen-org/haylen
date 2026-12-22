#pragma once

#include <functional>
#include <string>

#include "haylen/content/PackSource.hpp"
#include "haylen/content/PackSourceClient.hpp"

namespace haylen::content {

// A source of packs that a plugin of any language adds through `haylen.content.PackSources`, such as the native plugin of a store. It releases the source of the plugin as it ends.
class ContractPackSource final : public PackSource {
  public:
    explicit ContractPackSource(PackSourceClient source) noexcept : client(source) {}
    ~ContractPackSource() override;

    ContractPackSource(const ContractPackSource&) = delete;
    ContractPackSource& operator=(const ContractPackSource&) = delete;

    // A source that refuses the request delivers nothing, as one that failed to deliver the pack does.
    void acquire(const std::string& pack, std::function<void(const Progress&)> progress, Delivery done) override;

  private:
    PackSourceClient client;
};

} // namespace haylen::content
