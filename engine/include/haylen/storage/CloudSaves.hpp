#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/storage/SaveBackendClient.hpp"
#include "haylen/storage/SaveBackendsProvider.hpp"
#include "haylen/storage/SaveCopy.hpp"
#include "haylen/storage/SaveSlots.hpp"
#include "haylen/storage/UserStorage.hpp"

namespace haylen::core {
class JobSystem;
template <typename Provider, typename Client> class NamedRegistry;
} // namespace haylen::core

namespace haylen::storage {

// Moves the save slots of the app between the device and the stores outside it that plugins add to `haylen.storage.SaveBackends`, such as the cloud saves of a platform. A copy takes the place of another one only when it goes on from it, so two devices that both played end in a conflict, which changes nothing until the player chose. Each operation answers once on the frame thread, with the failure of the slot or of the backend, a backend that leaves or lets the call go before it answers fails the operation, and nothing reaches an owner that ended.
class CloudSaves final {
  public:
    using Backends = core::NamedRegistry<SaveBackendsProvider, SaveBackendClient>;

    // What an operation left: how the two copies stand, with the slot of the device and the one of the backend where they hold it.
    struct Synced {
        SaveSlots::SyncState state = SaveSlots::SyncState::Unchanged;
        std::optional<SaveSlots::Info> device{};
        std::optional<SaveSlots::Info> cloud{};
    };

    // What a player chose in a conflict, in the words of `SaveSlots::ImportPolicy`: the slot of the device stays, the copy of the backend takes its place, or merged data takes the place of both.
    enum class Choice : std::uint8_t {
        Keep,
        Replace,
        Merge,
    };

    // The choice with the ids of the two copies that the player saw, and the data and the summary of a merge.
    struct Resolution {
        std::string device;
        std::string cloud;
        Choice choice = Choice::Keep;
        core::Json data = nullptr;
        core::Json summary = core::Json::object();
    };

    CloudSaves(core::JobSystem& system, UserStorage& storage, SaveSlots& slots, const Backends& registry) noexcept : jobs(system), userStorage(storage), saveSlots(slots), backends(registry) {}

    // Each throws `std::invalid_argument` for a backend that no plugin added, and fails with `SaveSlots::NewerVersionError` when a newer version of the app wrote one of the copies, which then both stay as they are. Uploads the slot of the device when it goes on from the copy of the backend, and answers `Stored`, `Unchanged`, `Behind` or `Conflict`. Fails for a slot that the device lacks.
    void push(std::string_view backend, std::string slot, UserStorage::Done<Synced> done, core::Lifetime owner = {});

    // Downloads the slot and takes it when it goes on from the slot of the device, and answers `Replaced`, `Unchanged` or `Conflict`.
    void pull(std::string_view backend, std::string slot, UserStorage::Done<Synced> done, core::Lifetime owner = {});

    // Settles a conflict: the backend and then the device take the copy that stays, which goes on from both, so every other device takes it without asking. When one of the copies is no longer the one that the player saw, it writes nothing over it and answers how they stand now. Throws `std::invalid_argument` for merged data or a summary that JSON text cannot hold.
    void resolve(std::string_view backend, std::string slot, Resolution resolution, UserStorage::Done<Synced> done, core::Lifetime owner = {});

    // Answers the slot of the backend as it is stored, before any migration, or nothing when the backend lacks it.
    void readRemote(std::string_view backend, std::string slot, UserStorage::Done<std::optional<SaveSlots::Stored>> done, core::Lifetime owner = {});

    // Answers the slots that the backend holds in the order in which it lists them, as a load menu shows them, which downloads each one for what it tells of itself. One that this app cannot read is `damaged`.
    void listRemote(std::string_view backend, UserStorage::Done<std::vector<SaveSlots::Info>> done, core::Lifetime owner = {});

    // Removes the slot from the backend, keeping the slot of the device.
    void removeRemote(std::string_view backend, std::string slot, UserStorage::Done<void> done, core::Lifetime owner = {});

  private:
    // A backend that an operation found, with the lifetime that ends when it leaves its registry.
    struct Backend {
        std::string name;
        SaveBackendClient client{};
        core::Lifetime lifetime{};
    };

    // A copy that a backend gave, with what names its content there.
    struct Download {
        std::optional<SaveCopy> copy{};
        std::string version{};
    };

    // The bytes that a backend gave for a slot.
    struct Received {
        bool found = false;
        std::string bytes;
        std::string version;
    };

    // The slots of a backend while their downloads tell what each one is. The place of a slot that left the backend meanwhile stays empty.
    struct Listing {
        Backend backend;
        std::vector<std::string> names;
        std::vector<std::optional<SaveSlots::Info>> infos;
        std::size_t asked = 0;
        std::size_t answered = 0;
        bool failed = false;
        UserStorage::Done<std::vector<SaveSlots::Info>> done;
        core::Lifetime owner{};
    };

    // A push or a resolution on its way through the storage and the backend.
    struct Exchange {
        Backend backend;
        std::string slot;
        UserStorage::Done<Synced> done;
        core::Lifetime owner{};
        std::optional<Resolution> resolution{};
        std::optional<SaveCopy> device{};
        Download cloud{};
        int uploads = 0;
    };

    // How often an upload tries again after another device stored its copy a moment before.
    static constexpr int kMaxUploads = 3;

    // How many slots of a listing download at once.
    static constexpr std::size_t kDownloadsAtOnce = 4;

    // The code of a backend whose copy is no longer the one that the app compared.
    static constexpr std::string_view kChanged = "conflict";

    void start(const std::shared_ptr<Exchange>& exchange);
    void compare(const std::shared_ptr<Exchange>& exchange);
    void decide(const std::shared_ptr<Exchange>& exchange);
    void upload(const std::shared_ptr<Exchange>& exchange, SaveCopy copy);
    void send(const std::shared_ptr<Exchange>& exchange, const SaveCopy& copy, const std::string& text);
    void finish(const std::shared_ptr<Exchange>& exchange, SaveCopy copy);
    void answer(const Exchange& exchange, SaveSlots::SyncState state);

    // Returns the copy that the player chose while both copies are the ones that the player saw, and nothing otherwise.
    [[nodiscard]] std::optional<SaveCopy> choose(const Exchange& exchange) const;

    // Asks the backend for the bytes of a slot, which are copied, since they live only while the backend answers.
    void fetch(const Backend& backend, const std::string& slot, const core::Lifetime& owner, UserStorage::Done<Received> done);

    // Downloads the next slot of a listing and notes what it is, and answers the listing after the last one.
    void describeNext(const std::shared_ptr<Listing>& listing);

    // Downloads a slot and reads its copy on the I/O pool, and fails for one that this app cannot read.
    void download(const Backend& backend, const std::string& slot, const core::Lifetime& owner, UserStorage::Done<Download> done);
    [[nodiscard]] Backend find(std::string_view backend) const;
    // Asks the backend and answers what `read` makes of its reply, or its failure after the sentence that says what it could not do.
    template <typename Reply, typename T, typename Read> static void ask(core::JobSystem& jobs, const Backend& backend, std::string refused, core::Lifetime owner, UserStorage::Done<T> done, Read read, const std::function<void(HaylenCallback answered)>& call);

    core::JobSystem& jobs;
    UserStorage& userStorage;
    SaveSlots& saveSlots;
    const Backends& backends;
};

} // namespace haylen::storage

namespace haylen::core {

template <> struct EnumNames<haylen::storage::CloudSaves::Choice> : EnumTable<haylen::storage::CloudSaves::Choice> {
    static constexpr std::array<Entry, 3> kNames{{{"keep", Value::Keep}, {"replace", Value::Replace}, {"merge", Value::Merge}}};
};

} // namespace haylen::core
