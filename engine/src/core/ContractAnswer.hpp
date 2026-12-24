#pragma once

#include <format>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::core {

// Waits for the one answer that an entry of a registry of the contract gives through a callback, such as the lobbies that a matchmaker found. The reader hears it once: the answer of the entry, or the failure of an entry that refused the call, left its registry or released the callback without an answer, so nobody waits for an entry that is gone. Nothing reaches a reader whose owner ended.
template <typename Given> class ContractAnswer final {
  public:
    // The answer lives only while the reader runs.
    using Reader = std::function<void(const Result<const Given*>& answer)>;

    // Hears what the entry reports through the callback, and returns whether it came before the answer, such as the progress of a download, which the reader then never hears.
    using Progress = std::function<bool(const Given& given)>;

    // The entry that a call asks, with the words that start the sentence of its failure, such as `The matchmaker "store-network.Lobbies"`, and the lifetime that ends when it leaves its registry.
    struct Entry {
        std::string name;
        Lifetime lifetime{};
    };

    // Runs the call with the callback that it hands to the entry, and never throws the refusal of the entry, while an owner that already ended asks nothing. The reader hears an entry that left or let the callback go in the next poll of the event loop, outside the code of the plugin.
    static void ask(JobSystem& jobs, Entry entry, Lifetime owner, Reader reader, const std::function<void(HaylenCallback done)>& call, Progress progress = {}) {
        if (owner.isEnded()) {
            return;
        }

        const std::shared_ptr<ContractAnswer> answer(new ContractAnswer(jobs, std::move(entry.name), std::move(owner), std::move(reader)));
        // clang-format off
        answer->leaving = entry.lifetime.onEnd([held = std::weak_ptr<ContractAnswer>(answer)] {
            if (const std::shared_ptr<ContractAnswer> waiting = held.lock()) {
                waiting->giveUp("was removed before it answered");
            }
        });
        // clang-format on
        if (!answer->isWaiting()) {
            return;
        }

        try {
            // clang-format off
            call(ContractCallback::make<Given>([answer, progress = std::move(progress)](const Given& given) {
                if (answer->isWaiting() && !(progress && progress(given))) {
                    answer->tell(&given);
                }
            }));
            // clang-format on
        } catch (const ContractError& refusal) {
            answer->tell(Failure::from(refusal));
        }
    }

    ContractAnswer(const ContractAnswer&) = delete;
    ContractAnswer& operator=(const ContractAnswer&) = delete;

    // The callback holds the answer, so the answer goes once the entry released it.
    ~ContractAnswer() {
        leaving.disconnect();
        giveUp("gave no answer");
    }

  private:
    ContractAnswer(JobSystem& system, std::string text, Lifetime holder, Reader function) : jobs(system), name(std::move(text)), owner(std::move(holder)), reader(std::move(function)) {}

    [[nodiscard]] bool isWaiting() const noexcept {
        return reader != nullptr && !owner.isEnded();
    }

    void tell(const Result<const Given*>& answer) {
        const Reader told = std::exchange(reader, nullptr);
        leaving.disconnect();
        if (told && !owner.isEnded()) {
            told(answer);
        }
    }

    void giveUp(std::string_view reason) {
        if (!isWaiting()) {
            return;
        }

        jobs.postToFrame([told = std::exchange(reader, nullptr), failure = Failure{.message = std::format("{} {}.", name, reason)}] { told(failure); }, owner);
    }

    JobSystem& jobs;
    std::string name;
    Lifetime owner;
    Reader reader;
    Connection leaving;
};

} // namespace haylen::core
