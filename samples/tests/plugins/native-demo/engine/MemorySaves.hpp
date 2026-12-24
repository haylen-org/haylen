#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <haylen/storage/SaveBackendProvider.hpp>

namespace native_demo_plugin {

// The save backend "native-demo.Saves", whose slots live in the memory of the app, as a plugin brings the cloud saves of a store or of a service. It names each content that it stores, so it compares and stores in one step, and it answers every call at once, inside the call.
class MemorySaves final : public haylen::storage::SaveBackendProvider {
  public:
    void uploadSlot(std::string_view slot, std::span<const std::byte> bytes, std::string_view expected, HaylenCallback done) override;
    void downloadSlot(std::string_view slot, HaylenCallback done) override;
    void removeSlot(std::string_view slot, HaylenCallback done) override;
    void listSlots(HaylenCallback done) override;

  private:
    struct Stored {
        std::string version;
        std::vector<std::byte> bytes;
    };

    std::map<std::string, Stored, std::less<>> slots;
    std::uint64_t uploads = 0;
};

} // namespace native_demo_plugin
