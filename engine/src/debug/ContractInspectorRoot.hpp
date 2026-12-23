#pragma once

#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/JsonReader.hpp"
#include "haylen/debug/Inspector.hpp"
#include "haylen/debug/InspectorRootClient.hpp"

namespace haylen::debug {

// A root of the inspector that a plugin of any language gives through `haylen.debug.InspectorRoots`, whose listings arrive as the JSON text that `Inspector::describeEntry` writes.
class ContractInspectorRoot final : public Inspector::Root {
  public:
    ContractInspectorRoot(std::string rootName, InspectorRootClient rootClient) : name(std::move(rootName)), client(rootClient) {}

    void summarize(std::string& value) override;
    void list(std::span<const std::string> path, Inspector::Listing& listing) override;
    void set(std::span<const std::string> path, std::string_view text) override;
    void highlight(std::span<const std::string> path) override;

  private:
    // Reads an entry of the listing, whose sentences name the root of the plugin.
    static void readEntry(const core::JsonReader& item, Inspector::Entry& entry);

    // Throws `std::invalid_argument` with the sentence of a refusal of the plugin, as the inspector does for a path that leads nowhere.
    template <typename Call> decltype(auto) ask(Call call) const;

    std::string name;
    InspectorRootClient client;
};

} // namespace haylen::debug
