#pragma once

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::nodes3d {

// The plain description of a behavior graph, as `KHR_interactivity` writes it in a glTF file, which `BehaviorGraph3D` checks and compiles.
struct BehaviorGraphData3D {
    // A constant with the pointer of the object that a reference names, such as `/nodes/3`, which the player resolves against the model that it moves.
    struct Constant {
        BehaviorValue3D value{};
        std::string pointer{};
    };

    struct Variable {
        std::string name{};
        Constant value{};
    };

    // A value socket that an event or the declaration of an operation of another extension defines, with its value before anything sets it.
    struct Socket {
        std::string id{};
        Constant value{};
    };

    // An event of the app with the id that the app knows it by, or without one for an event that only the graph hears.
    struct Event {
        std::string id{};
        std::string name{};
        std::vector<Socket> sockets{};
    };

    // An operation that nodes run, with the extension that defines it and the sockets that the file declares for it, or without them for an operation of `KHR_interactivity` itself.
    struct Declaration {
        std::string operation{};
        std::string extension{};
        std::vector<Socket> inputs{};
        std::vector<Socket> outputs{};
    };

    // Where an input of a node takes its value from: the output `socket` of an earlier node, or a constant without one. The type is the one that the file writes, which an input that takes the value of a node may leave out.
    struct Input {
        std::string id{};
        std::optional<BehaviorValue3D::Type> type{};
        Constant value{};
        std::optional<std::size_t> node{};
        std::string socket = "value";
    };

    // An output flow of a node with the later node that it activates through its input flow `socket`.
    struct Flow {
        std::string id{};
        std::size_t node = 0;
        std::string socket = "in";
    };

    // One node, with the values of its configuration as the file writes them, each a JSON list.
    struct Node {
        std::size_t declaration = 0;
        std::map<std::string, core::Json, std::less<>> configuration{};
        std::vector<Input> inputs{};
        std::vector<Flow> flows{};
    };

    std::string name{};
    std::vector<BehaviorValue3D::Type> types{};
    std::vector<Variable> variables{};
    std::vector<Event> events{};
    std::vector<Declaration> declarations{};
    std::vector<Node> nodes{};

    // Why the graph cannot run, for a graph of a file that breaks the rules of the extension, which leaves the other graphs of the file and the rest of the model as they are.
    std::string problem{};
};

} // namespace haylen::nodes3d
