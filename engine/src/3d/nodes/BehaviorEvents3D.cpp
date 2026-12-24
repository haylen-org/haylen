#include "3d/nodes/BehaviorEvents3D.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/nodes/BehaviorCall3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"

namespace haylen::nodes3d {

// A node that hears an event, whose outputs the player writes before it runs.
class BehaviorEvents3D::HearOperation final : public BehaviorOperation3D {
  public:
    void activate(BehaviorCall3D& call, std::size_t, std::uint32_t) const override {
        call.follow(0);
    }
};

class BehaviorEvents3D::StopOperation final : public BehaviorOperation3D {
  public:
    void activate(BehaviorCall3D& call, std::size_t, std::uint32_t) const override {
        const BehaviorReference3D event = call.getInput(1).reference;
        call.getPlayer().stopPropagation(event, call.getInput(0).getBool());
        call.follow(0);
    }
};

class BehaviorEvents3D::SendOperation final : public BehaviorOperation3D {
  public:
    SendOperation(std::size_t index, std::size_t sockets) noexcept : event(index), count(sockets) {}

    void activate(BehaviorCall3D& call, std::size_t, std::uint32_t) const override {
        call.getPlayer().send(event, call.collectInputs(0, count));
        call.follow(0);
    }

  private:
    std::size_t event = 0;
    std::size_t count = 0;
};

// The template of a message, cut into the texts between its parameters.
class BehaviorEvents3D::LogOperation final : public BehaviorOperation3D {
  public:
    // A text with the parameter that follows it, or none for the last one.
    struct Piece {
        std::string text{};
        std::string parameter{};
        std::size_t input = 0;
    };

    LogOperation(std::int32_t level, std::vector<Piece> parts) noexcept : severity(level), pieces(std::move(parts)) {
        std::size_t letters = 0;
        for (const Piece& piece : pieces) {
            letters += piece.text.size();
        }

        extraCost = pieces.size() / kPiecesPerOperation + letters / kLettersPerOperation;
    }

    [[nodiscard]] std::size_t getExtraCost() const noexcept override {
        return extraCost;
    }

    void activate(BehaviorCall3D& call, std::size_t, std::uint32_t) const override {
        std::string message;
        for (const Piece& piece : pieces) {
            message += piece.text;
            if (!piece.parameter.empty()) {
                message += call.getInput(piece.input).toText();
            }
        }

        call.getPlayer().getTarget().logMessage(severity, message);
        call.follow(0);
    }

    // Cuts a template at its parameters in curly brackets, where two brackets stand for one of the text, or returns none for a bracket without its pair.
    [[nodiscard]] static std::optional<std::vector<Piece>> read(std::string_view text) {
        std::vector<Piece> result(1);
        for (std::size_t offset = 0; offset < text.size(); ++offset) {
            const char letter = text[offset];
            if (letter != '{' && letter != '}') {
                result.back().text += letter;
                continue;
            }

            if (offset + 1 < text.size() && text[offset + 1] == letter) {
                result.back().text += letter;
                ++offset;
                continue;
            }

            const std::size_t end = text.find_first_of("{}", offset + 1);
            if (letter == '}' || end == std::string_view::npos || text[end] != '}') {
                return std::nullopt;
            }

            result.back().parameter = text.substr(offset + 1, end - offset - 1);
            result.emplace_back();
            offset = end;
        }

        return result;
    }

  private:
    // A parameter costs as much as a socket of a node, and a line of text as much as a node.
    static constexpr std::size_t kPiecesPerOperation = 16;
    static constexpr std::size_t kLettersPerOperation = 256;

    std::int32_t severity = 0;
    std::vector<Piece> pieces;
    std::size_t extraCost = 0;
};

void BehaviorEvents3D::addTo(BehaviorOperations3D& operations) {
    operations.addBuiltIn({}, "event/onStart", makeStart);
    operations.addBuiltIn({}, "event/onTick", makeTick);
    operations.addBuiltIn({}, "event/receive", makeReceive);
    operations.addBuiltIn({}, "event/stopPropagation", makeStop);
    operations.addBuiltIn({}, "event/send", makeSend);
    operations.addBuiltIn({}, "debug/log", makeLog);
    operations.addBuiltIn("KHR_node_selectability", "event/onSelect", makeSelect);
    operations.addBuiltIn("KHR_node_hoverability", "event/onHoverIn", [](BehaviorSetup3D& setup) { return makeHover(setup, BehaviorGraph3D::Trigger::Kind::HoverIn); });
    operations.addBuiltIn("KHR_node_hoverability", "event/onHoverOut", [](BehaviorSetup3D& setup) { return makeHover(setup, BehaviorGraph3D::Trigger::Kind::HoverOut); });
}

std::unique_ptr<BehaviorOperation3D> BehaviorEvents3D::makeStart(BehaviorSetup3D& setup) {
    setup.setTrigger(BehaviorGraph3D::Trigger::Kind::Start);
    return hear(setup);
}

std::unique_ptr<BehaviorOperation3D> BehaviorEvents3D::makeTick(BehaviorSetup3D& setup) {
    setup.setTrigger(BehaviorGraph3D::Trigger::Kind::Tick);
    setup.addOutput("timeSinceStart", BehaviorValue3D::Type::Float);
    setup.addOutput("timeSinceLastTick", BehaviorValue3D::Type::Float);
    return hear(setup);
}

std::unique_ptr<BehaviorOperation3D> BehaviorEvents3D::makeReceive(BehaviorSetup3D& setup) {
    const std::vector<BehaviorGraphData3D::Event>& events = setup.getGraph().events;
    const std::size_t event = setup.readIndex("event", events.size());
    setup.setTrigger(BehaviorGraph3D::Trigger::Kind::Event, event);
    for (const BehaviorGraphData3D::Socket& socket : events[event].sockets) {
        setup.addOutput(socket.id, socket.value);
    }

    return hear(setup);
}

std::unique_ptr<BehaviorOperation3D> BehaviorEvents3D::makeSelect(BehaviorSetup3D& setup) {
    hearNode(setup, BehaviorGraph3D::Trigger::Kind::Select);
    setup.addOutput("selectedNode", BehaviorValue3D::Type::Ref);
    setup.addOutput("controllerIndex", BehaviorGraphData3D::Constant{.value = BehaviorValue3D::fromInt(-1)});
    setup.addOutput("selectionPoint", BehaviorValue3D::Type::Float3);
    setup.addOutput("selectionRayOrigin", BehaviorValue3D::Type::Float3);
    return hear(setup);
}

std::unique_ptr<BehaviorOperation3D> BehaviorEvents3D::makeHover(BehaviorSetup3D& setup, BehaviorGraph3D::Trigger::Kind kind) {
    hearNode(setup, kind);
    setup.addOutput("hoveredNode", BehaviorValue3D::Type::Ref);
    setup.addOutput("controllerIndex", BehaviorGraphData3D::Constant{.value = BehaviorValue3D::fromInt(-1)});
    return hear(setup);
}

std::unique_ptr<BehaviorOperation3D> BehaviorEvents3D::makeStop(BehaviorSetup3D& setup) {
    setup.addEntry("in");
    setup.addInput("stopImmediate", BehaviorValue3D::Type::Bool);
    setup.addInput("event", BehaviorValue3D::Type::Ref);
    setup.addFlow("out");
    return std::make_unique<StopOperation>();
}

std::unique_ptr<BehaviorOperation3D> BehaviorEvents3D::makeSend(BehaviorSetup3D& setup) {
    const std::vector<BehaviorGraphData3D::Event>& events = setup.getGraph().events;
    const std::size_t event = setup.readIndex("event", events.size());
    setup.addEntry("in");
    for (const BehaviorGraphData3D::Socket& socket : events[event].sockets) {
        setup.addInput(socket.id, socket.value.value.type);
    }

    setup.addFlow("out");
    return std::make_unique<SendOperation>(event, events[event].sockets.size());
}

// A node whose severity or message is missing or damaged takes the default configuration, which writes an empty message.
std::unique_ptr<BehaviorOperation3D> BehaviorEvents3D::makeLog(BehaviorSetup3D& setup) {
    const std::optional<std::int32_t> severity = setup.readInt("severity");
    const std::optional<std::string> message = setup.readText("message");
    std::optional<std::vector<LogOperation::Piece>> pieces = severity && message ? LogOperation::read(*message) : std::nullopt;
    setup.addEntry("in");
    setup.addFlow("out");
    if (!pieces) {
        return std::make_unique<LogOperation>(0, std::vector<LogOperation::Piece>());
    }

    std::vector<std::string> parameters;
    for (LogOperation::Piece& piece : *pieces) {
        if (piece.parameter.empty()) {
            continue;
        }

        const auto position = std::ranges::find(parameters, piece.parameter);
        piece.input = static_cast<std::size_t>(position - parameters.begin());
        if (position == parameters.end()) {
            setup.addInput(piece.parameter, setup.getInput(piece.parameter));
            parameters.push_back(piece.parameter);
        }
    }

    return std::make_unique<LogOperation>(*severity, std::move(*pieces));
}

void BehaviorEvents3D::hearNode(BehaviorSetup3D& setup, BehaviorGraph3D::Trigger::Kind kind) {
    const std::optional<std::int32_t> node = setup.readInt("nodeIndex");
    if (node && *node >= 0) {
        setup.setTrigger(kind, static_cast<std::size_t>(*node));
    }
}

std::unique_ptr<BehaviorOperation3D> BehaviorEvents3D::hear(BehaviorSetup3D& setup) {
    setup.addOutput("event", BehaviorValue3D::Type::Ref);
    setup.addFlow("out");
    return std::make_unique<HearOperation>();
}

} // namespace haylen::nodes3d
