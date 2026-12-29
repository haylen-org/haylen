#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/OutputsClient.hpp"

namespace haylen::core {
class EventBus;
}

namespace haylen::graphics {
class Device;
}

namespace haylen::platform {

class Displays;
class ProvidedDisplays;

// The outputs of the app on other displays, as `Output` describes. The engine owns it and opens the surface of each output on the GPU device as the platform reports it through `haylen.platform.Outputs`, and it publishes `outputShown`, `outputHidden`, `outputResized` and `outputClosed`, and the pointer over an output as `outputInput`. Every method runs on the frame thread.
class Outputs final {
  public:
    // The events of the outputs, whose texts are valid while the event is delivered. Scripts receive the output itself, and plugins of the contract its number, with which they call `haylen.platform.AppOutputs`.
    struct OutputShown {
        std::shared_ptr<Output> output;
        std::string_view display;
        int width = 0;
        int height = 0;
        float pixelDensity = 1.0F;

        [[nodiscard]] std::uint32_t getNumber() const noexcept {
            return output->getId();
        }

        static void describe(core::TypeBuilder<OutputShown>& type) {
            type.name("OutputShown").category(core::TypeDescriptor::Category::Event).property<&OutputShown::getNumber>("output").field<&OutputShown::display>("display").field<&OutputShown::width>("width").field<&OutputShown::height>("height").field<&OutputShown::pixelDensity>("pixelDensity");
        }
    };
    struct OutputResized {
        std::shared_ptr<Output> output;
        std::string_view display;
        int width = 0;
        int height = 0;
        float pixelDensity = 1.0F;

        [[nodiscard]] std::uint32_t getNumber() const noexcept {
            return output->getId();
        }

        static void describe(core::TypeBuilder<OutputResized>& type) {
            type.name("OutputResized").category(core::TypeDescriptor::Category::Event).property<&OutputResized::getNumber>("output").field<&OutputResized::display>("display").field<&OutputResized::width>("width").field<&OutputResized::height>("height").field<&OutputResized::pixelDensity>("pixelDensity");
        }
    };
    struct OutputHidden {
        std::shared_ptr<Output> output;

        [[nodiscard]] std::uint32_t getNumber() const noexcept {
            return output->getId();
        }

        static void describe(core::TypeBuilder<OutputHidden>& type) {
            type.name("OutputHidden").category(core::TypeDescriptor::Category::Event).property<&OutputHidden::getNumber>("output");
        }
    };

    // The reason of a closed output is there only when the platform gave one.
    struct OutputClosed {
        std::shared_ptr<Output> output;
        std::string_view display;
        Output::Ending ending = Output::Ending::App;
        std::optional<std::string_view> reason;

        [[nodiscard]] std::uint32_t getNumber() const noexcept {
            return output->getId();
        }

        static void describe(core::TypeBuilder<OutputClosed>& type) {
            type.name("OutputClosed").category(core::TypeDescriptor::Category::Event).property<&OutputClosed::getNumber>("output").field<&OutputClosed::display>("display").field<&OutputClosed::ending>("ending").field<&OutputClosed::reason>("reason");
        }
    };

    // The input of the pointer over an output in its points, which scripts read with its type, position, button, scroll and touches.
    struct OutputInput {
        std::shared_ptr<Output> output;
        const Event* input = nullptr;

        [[nodiscard]] std::uint32_t getNumber() const noexcept {
            return output->getId();
        }

        static void describe(core::TypeBuilder<OutputInput>& type) {
            type.name("OutputInput").category(core::TypeDescriptor::Category::Event).property<&OutputInput::getNumber>("output");
        }
    };

    static void addEvents(core::TypeRegistry& types);

    Outputs(OutputsClient client, Displays& displays, ProvidedDisplays& provided, graphics::Device& graphics, core::EventBus& events);
    ~Outputs();

    Outputs(const Outputs&) = delete;
    Outputs& operator=(const Outputs&) = delete;

    // Opens an output on the display with the id. Throws `std::invalid_argument` for a display that is not connected, the display of the window, a display that shows another output or a size that is not positive and finite.
    [[nodiscard]] std::shared_ptr<Output> open(std::string_view display, const Output::Options& options);

    // Closes an output that is not closed yet, which publishes `outputClosed` with the ending `app`.
    void close(Output& output);

    // The outputs that are not closed, in the order they opened.
    [[nodiscard]] std::span<const std::shared_ptr<Output>> getAll() const noexcept;

    // Reads the report of the output with the number again, as the platform announced with `Event::Type::OutputChanged`.
    void refresh(std::uint32_t number);

    // Follows the displays as they changed: ends the outputs whose display the displays no longer list, which publishes `outputClosed` with the ending `disconnected`, takes the work area and the appearance of each display, and shows, resizes or hides the outputs of displays that plugins provide on their surfaces.
    void followDisplays();

    // Ends the outputs that the platform refused as they opened, one frame after they opened, as the platform announces the end of an output, which publishes `outputClosed` with the ending `unsupported` and the reason. Returns whether any ended.
    bool endRefused();

    // Publishes an event of the pointer over an output.
    void receiveInput(const Event& event);

  private:
    struct Refusal {
        std::uint32_t number = 0;
        std::string reason;
    };

    [[nodiscard]] Output* find(std::uint32_t number) const noexcept;

    // Returns the pointer that the list of the open outputs keeps, for an event that hands the output to the app.
    [[nodiscard]] std::shared_ptr<Output> share(const Output& output) const;
    [[nodiscard]] core::ScopedConnection closeWithOwner(Output& output, const core::Lifetime& owner);
    void follow(Output& output) const;
    void showProvided(Output& output);
    void show(Output& output, const gpu::Surface& surface, float pixelDensity, bool placed);
    void hide(Output& output);
    void end(Output& output, Output::Ending ending, std::string_view reason);
    void releaseSurface(Output& output);
    [[nodiscard]] gpu::Surface prepare(const Output& output, const gpu::Surface& surface) const;

    // Let go of every surface with a GPU device that was lost, and open them again on the one that replaced it.
    void releaseSurfaces();
    void restoreSurfaces();

    OutputsClient service;
    Displays& displays;
    ProvidedDisplays& plugins;
    graphics::Device& graphics;
    core::EventBus& events;
    std::vector<std::shared_ptr<Output>> outputs;
    std::vector<std::shared_ptr<Output>> snapshot;
    std::vector<Refusal> refusals;
    std::vector<Refusal> refused;
    std::uint32_t nextId = 1;
    core::LifetimeSource lifetime;
};

} // namespace haylen::platform
