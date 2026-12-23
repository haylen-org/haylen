#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/debug/Console.hpp"

namespace haylen::platform {

// Carries what arrives from outside the app for the console of the running engine, from the development server or the web page: lines to run, requests for the list of commands and requests to inspect the values of the app, and their answers back. Requests may arrive from any thread and while no app runs, so they wait in the relay of the process until the debug plugin of the next frame takes them, and each answer runs on the frame thread. A request names the owner that its answer reaches, which withdraws the requests that still wait once it ends, such as a development connection that ends with the app that launched it.
class ConsoleRelay final {
  public:
    using Reply = std::function<void(const debug::Console::Result& result)>;

    // Receives the commands as an array of `{name, usage, help, arguments}`, where `arguments` names the kind of each argument, with `?` after an optional one.
    using ListReply = std::function<void(const core::Json& commands)>;

    // Receives `{path, entries}` with the entries of the inspector of the value at the path, or `false` and the error as `{code, message}`.
    using InspectionReply = std::function<void(bool ok, const core::Json& result)>;

    struct Request {
        std::string line;
        Reply reply;
    };

    struct Inspection {
        std::vector<std::string> path;
        InspectionReply reply;
    };

    // The web page, which lasts as long as the process, submits without an owner.
    void submit(std::string line, Reply reply, const void* owner = nullptr);
    void requestCommands(ListReply reply, const void* owner = nullptr);
    void requestInspection(std::vector<std::string> path, InspectionReply reply);

    // Whether the app runs the lines outside a development run too, such as an embedded app while the console of the app around it is on, which the debug plugin reads as the app starts.
    void setOpen(bool value) noexcept {
        open.store(value, std::memory_order_relaxed);
    }
    [[nodiscard]] bool isOpen() const noexcept {
        return open.load(std::memory_order_relaxed);
    }

    // Drops the requests of the owner that no frame took yet, so their answers never reach it.
    void withdraw(const void* owner);

    [[nodiscard]] std::vector<Request> take();
    [[nodiscard]] std::vector<ListReply> takeCommandRequests();
    [[nodiscard]] std::vector<Inspection> takeInspections();

  private:
    struct PendingLine {
        Request request;
        const void* owner = nullptr;
    };

    struct PendingListing {
        ListReply reply;
        const void* owner = nullptr;
    };

    std::atomic<bool> open = false;
    std::mutex mutex;
    std::vector<PendingLine> pending;
    std::vector<PendingListing> listings;
    std::vector<Inspection> inspections;
};

} // namespace haylen::platform
