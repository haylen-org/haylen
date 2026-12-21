#pragma once

#include <cstdint>
#include <string>
#include <utility>

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenNet.h>

#include "HeldCallback.hpp"

namespace native_demo {

class MemoryMatchmaker;

// The place of one member in a lobby of the demo matchmaker, which reports what happens to the lobby to the callback of whoever opened it.
class MemoryLobby final {
  public:
    MemoryLobby(MemoryMatchmaker& owner, std::string room, std::string member, HeldCallback events) noexcept : matchmaker(owner), roomId(std::move(room)), memberId(std::move(member)), callback(std::move(events)) {}
    MemoryLobby(const MemoryLobby&) = delete;
    MemoryLobby& operator=(const MemoryLobby&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&kTable, this};
    }

    [[nodiscard]] const std::string& getRoom() const noexcept {
        return roomId;
    }

    [[nodiscard]] const std::string& getMember() const noexcept {
        return memberId;
    }

    // Answers an event of a kind with every other field empty.
    [[nodiscard]] static HaylenNetLobbyEvent makeEvent(std::uint32_t kind) noexcept;

    void report(const HaylenNetLobbyEvent& event) const;

  private:
    static HaylenResult setData(void* self, HaylenVariant data, HaylenError* error) noexcept;
    static void release(void* self) noexcept;

    static const HaylenNetLobbyTable kTable;

    MemoryMatchmaker& matchmaker;
    std::string roomId;
    std::string memberId;
    HeldCallback callback;
};

} // namespace native_demo
