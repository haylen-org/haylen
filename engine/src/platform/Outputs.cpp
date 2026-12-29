#include "haylen/platform/Outputs.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/EventBus.hpp"
#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/platform/Displays.hpp"
#include "platform/ContractOutputs.hpp"
#include "platform/OutputReport.hpp"
#include "platform/ProvidedDisplays.hpp"

namespace haylen::platform {

Outputs::Outputs(OutputsClient client, Displays& known, ProvidedDisplays& provided, graphics::Device& device, core::EventBus& bus) : service(client), displays(known), plugins(provided), graphics(device), events(bus) {
    graphics.follow({.released = [this](gpu::Device&) { releaseSurfaces(); }, .refill = [this] { restoreSurfaces(); }}, lifetime.getLifetime());
}

// The app that stops lets go of its outputs without hearing of them.
Outputs::~Outputs() {
    for (const std::shared_ptr<Output>& output : outputs) {
        releaseSurface(*output);
        if (!output->provided) {
            service.close(output->id);
        }

        output->state = Output::State::Closed;
        output->ownerEnding = {};
    }
}

std::shared_ptr<Output> Outputs::open(std::string_view display, const Output::Options& options) {
    if (displays.find(display) == nullptr) {
        throw std::invalid_argument("There is no display \"" + std::string(display) + "\" to open an output on. The function \"display.list()\" lists the displays.");
    }

    if (!std::isfinite(options.size.x) || !std::isfinite(options.size.y) || options.size.x <= 0.0F || options.size.y <= 0.0F) {
        throw std::invalid_argument("The window of an output needs a positive \"width\" and \"height\" in points.");
    }

    if (display == displays.getWindowDisplay().id) {
        throw std::invalid_argument("The display \"" + std::string(display) + "\" shows the window of the app, so it shows no output.");
    }

    if (std::ranges::any_of(outputs, [display](const std::shared_ptr<Output>& open) { return open->displayId == display; })) {
        throw std::invalid_argument("The display \"" + std::string(display) + "\" shows another output already.");
    }

    auto output = std::make_shared<Output>(nextId++, std::string(display), options.clearColor);
    output->provided = plugins.find(display) != nullptr;
    follow(*output);

    // The surface of a display that a plugin provides is there already, and the output shows it when the engine follows the displays in its next frame, as an output of the system shows once the platform reported it.
    if (output->provided) {
        outputs.push_back(output);
        output->ownerEnding = closeWithOwner(*output, options.owner);
        plugins.announce();
        return output;
    }

    // A platform that cannot show the output, or that shows no outputs, ends it in the next frame, so the app hears of it as it hears of every other end. A platform that fails to answer leaves no output behind.
    const std::string_view refusal = service.isPresent() ? service.open(output->id, display, ContractOutputs::write(options)) : OutputsClient::kAbsent;
    outputs.push_back(output);
    if (!refusal.empty()) {
        refusals.push_back({.number = output->id, .reason = std::string(refusal)});
    }

    output->ownerEnding = closeWithOwner(*output, options.owner);
    return output;
}

// The output holds the connection, so an output that closed earlier waits for no owner.
core::ScopedConnection Outputs::closeWithOwner(Output& output, const core::Lifetime& owner) {
    return core::ScopedConnection(owner.onEnd([this, &output] { close(output); }));
}

// The output reads the work area and the appearance of its display, with the work area in its own points.
void Outputs::follow(Output& output) const {
    const Display* display = displays.find(output.displayId);
    if (display == nullptr) {
        return;
    }

    output.workArea = {display->workArea.x - display->bounds.x, display->workArea.y - display->bounds.y, display->workArea.width, display->workArea.height};
    output.appearance = display->appearance;
}

void Outputs::close(Output& output) {
    if (output.state == Output::State::Closed) {
        return;
    }

    end(output, Output::Ending::App, {});
}

std::span<const std::shared_ptr<Output>> Outputs::getAll() const noexcept {
    return outputs;
}

Output* Outputs::find(std::uint32_t number) const noexcept {
    const auto found = std::ranges::find(outputs, number, [](const std::shared_ptr<Output>& output) { return output->id; });
    return found != outputs.end() ? found->get() : nullptr;
}

std::shared_ptr<Output> Outputs::share(const Output& output) const {
    return *std::ranges::find(outputs, &output, &std::shared_ptr<Output>::get);
}

// A report that comes after the app closed the output finds nothing to change.
void Outputs::refresh(std::uint32_t number) {
    Output* output = find(number);
    if (output == nullptr) {
        return;
    }

    const OutputReport report = ContractOutputs::read(service.getReport(number));
    if (report.ending) {
        end(*output, *report.ending, report.reason);
        return;
    }

    // A window without area, such as one minimized on its display, shows nothing, like a window that has no surface.
    if (!report.surface || !report.surface->size.hasArea()) {
        hide(*output);
        return;
    }

    show(*output, *report.surface, report.pixelDensity, report.placed);
}

// A display leaves the list when the platform no longer shows the desktop on it, whether it was unplugged or turned off, so its output ends however the platform reported the change. The loop walks a snapshot, since each ending shortens the list and runs the listeners of the app.
void Outputs::followDisplays() {
    snapshot.assign(outputs.begin(), outputs.end());
    for (const std::shared_ptr<Output>& output : snapshot) {
        if (output->state == Output::State::Closed) {
            continue;
        }

        if (displays.find(output->displayId) == nullptr) {
            end(*output, Output::Ending::Disconnected, {});
            continue;
        }

        follow(*output);
        if (output->provided) {
            showProvided(*output);
        }
    }

    snapshot.clear();
}

// An output of a display that a plugin provides shows on the surface of that display while it is in the foreground, and hides while it is in the background, as the output of a platform does while the platform holds its surface back.
void Outputs::showProvided(Output& output) {
    const Displays::Provided* provided = plugins.find(output.displayId);
    if (provided == nullptr || !provided->foreground || !provided->surface.size.hasArea()) {
        hide(output);
        return;
    }

    show(output, provided->surface, provided->display.pixelDensity, true);
}

// A GPU device that draws into no surface beyond the window ends the output, since nothing can show it. The platform prepares the surface of a display that a plugin provides for the device first.
void Outputs::show(Output& output, const gpu::Surface& surface, float pixelDensity, bool placed) {
    // The surfaces come back with the GPU device that replaces a lost one.
    gpu::Device& gpu = graphics.getGpu();
    if (gpu.isLost()) {
        return;
    }

    const math::Vec2 size{static_cast<float>(surface.size.width), static_cast<float>(surface.size.height)};
    if (output.surface == 0) {
        try {
            output.surface = gpu.addSurface(prepare(output, surface));
        } catch (const std::runtime_error& error) {
            if (output.provided) {
                service.releaseSurface(output.id);
            }

            end(output, Output::Ending::Unsupported, error.what());
            return;
        }
    } else if (size != output.surfaceSize) {
        gpu.resizeSurface(output.surface, surface.size);
    }

    const bool resized = size != output.surfaceSize;
    output.surfaceSize = size;
    output.pixelDensity = pixelDensity;

    // An output that comes back at its size keeps its target, so the picture that the app drew shows again.
    if (!output.target.isValid() || output.target.getSize() != size) {
        output.target = graphics.createRenderTarget(surface.size.width, surface.size.height, {.filter = graphics::Texture::Filter::Nearest});
    }

    // An output whose window has not reached its place draws into it, which a window system may need before it places the window, and announces nothing until the window got there, so `outputShown` carries the size and the pixel density of the output on its display.
    if (!placed) {
        return;
    }

    const Output::State previous = std::exchange(output.state, Output::State::Shown);
    if (previous != Output::State::Shown) {
        events.emit(OutputShown{.output = share(output), .display = output.displayId, .width = surface.size.width, .height = surface.size.height, .pixelDensity = pixelDensity});
    } else if (resized) {
        events.emit(OutputResized{.output = share(output), .display = output.displayId, .width = surface.size.width, .height = surface.size.height, .pixelDensity = pixelDensity});
    }
}

void Outputs::hide(Output& output) {
    releaseSurface(output);
    output.surfaceSize = {};

    if (output.state != Output::State::Hidden) {
        output.state = Output::State::Hidden;
        events.emit(OutputHidden{.output = share(output)});
    }
}

void Outputs::releaseSurface(Output& output) {
    if (output.surface == 0) {
        return;
    }

    graphics.getGpu().removeSurface(output.surface);
    output.surface = 0;
    if (output.provided) {
        service.releaseSurface(output.id);
    }
}

void Outputs::releaseSurfaces() {
    for (const std::shared_ptr<Output>& output : outputs) {
        releaseSurface(*output);
    }
}

void Outputs::restoreSurfaces() {
    snapshot.assign(outputs.begin(), outputs.end());
    for (const std::shared_ptr<Output>& output : snapshot) {
        if (output->state == Output::State::Closed) {
            continue;
        }

        if (output->provided) {
            showProvided(*output);
        } else {
            refresh(output->id);
        }
    }

    snapshot.clear();
}

// The platform prepares the surface of a display that a plugin provides for the GPU device, and a platform that shows no outputs of its own hands the device that surface as it is.
gpu::Surface Outputs::prepare(const Output& output, const gpu::Surface& surface) const {
    if (!output.provided || !service.isPresent()) {
        return surface;
    }

    return ContractOutputs::read(service.prepareSurface(output.id, ContractOutputs::write(surface)));
}

// The GPU device lets go of the surface before the platform forgets the output and closes what showed it, however it ended.
void Outputs::end(Output& output, Output::Ending ending, std::string_view reason) {
    releaseSurface(output);
    if (!output.provided) {
        service.close(output.id);
    }

    output.state = Output::State::Closed;
    output.ending = ending;
    if (!reason.empty()) {
        core::Log::warning("The output {} on the display \"{}\" closed: {}", output.id, output.displayId, reason);
    }

    // The event goes out once the output left the list, so a listener that opens another output on the display finds it free.
    const std::shared_ptr<Output> kept = share(output);
    std::erase(outputs, kept);
    kept->ownerEnding = {};
    const std::optional<std::string_view> given = reason.empty() ? std::nullopt : std::optional(reason);
    events.emit(OutputClosed{.output = kept, .display = kept->displayId, .ending = ending, .reason = given});
}

// The loop walks the refusals of the frames before, since a listener of an ending may open another output that the platform refuses.
bool Outputs::endRefused() {
    refused.swap(refusals);
    bool ended = false;
    for (const Refusal& refusal : refused) {
        Output* output = find(refusal.number);
        if (output != nullptr) {
            end(*output, Output::Ending::Unsupported, refusal.reason);
            ended = true;
        }
    }

    refused.clear();
    return ended;
}

// The pointer over an output reaches the app in the points of the output, apart from the input of the window.
void Outputs::receiveInput(const Event& event) {
    const Output* output = find(event.output);
    if (output == nullptr) {
        return;
    }

    events.emit(OutputInput{.output = share(*output), .input = &event});
}

void Outputs::addEvents(core::TypeRegistry& types) {
    types.add<OutputShown>();
    types.add<OutputResized>();
    types.add<OutputHidden>();
    types.add<OutputClosed>();
    types.add<OutputInput>();
}

} // namespace haylen::platform
