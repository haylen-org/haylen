// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `02eaac869119b3c7f08f9c71eafa08677086832e93ae8db3425007f9429632be`.
#pragma once

#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.BackgroundAudio`, which calls the table of its provider. The audio of an app in the background, on a platform that halts apps in the background unless they declare to the system that they play audio there, such as iOS and Android. The runtime of such a platform runs the frames of an app that plays there, so the mixer keeps its streams full.
class BackgroundAudioClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.BackgroundAudio";
    static constexpr std::string_view kAbsent = "This platform keeps every app running in the background, so the audio of an app keeps playing there without a declaration.";

    BackgroundAudioClient() = default;
    explicit BackgroundAudioClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformBackgroundAudioTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] bool isDeclared() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->isDeclared(self);
    }

    void setEnabled(bool value) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->setEnabled(self, value);
    }

  private:
    const HaylenPlatformBackgroundAudioTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
