#include "support/BehaviorModel.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace haylen::test {

GltfFiles::File BehaviorModel::build(std::vector<core::Json> graphs) {
    GltfFiles::File file = GltfFiles::triangle();
    // clang-format off
    file.document.merge_patch(core::Json::parse(R"({
        "scenes": [{"nodes": [0, 4]}],
        "nodes": [
            {"name": "House", "children": [1, 2, 3]},
            {"name": "Door", "mesh": 0, "translation": [1, 0, 0]},
            {"name": "Lamp", "translation": [0, 2, 0], "extensions": {"KHR_lights_punctual": {"light": 0}}},
            {"name": "Lens", "translation": [0, 0, 6], "camera": 0},
            {"name": "Glass", "mesh": 0, "translation": [1, 0, 1], "extensions": {"KHR_node_selectability": {"selectable": false}, "KHR_node_hoverability": {"hoverable": false}}}
        ],
        "cameras": [{"type": "perspective", "perspective": {"yfov": 1.0, "znear": 0.1, "zfar": 50.0}}],
        "materials": [{"name": "Paint", "pbrMetallicRoughness": {"baseColorFactor": [1, 0, 0, 1], "metallicFactor": 0, "roughnessFactor": 0.5}}],
        "extensionsUsed": ["KHR_interactivity", "KHR_lights_punctual", "KHR_node_selectability", "KHR_node_hoverability", "VENDOR_test"],
        "extensions": {"KHR_lights_punctual": {"lights": [{"type": "point", "intensity": 10, "color": [1, 1, 1]}]}, "KHR_interactivity": {"graph": 0}}
    })"));
    // clang-format on
    file.document["meshes"][0]["primitives"][0]["material"] = 0;
    const std::size_t times = GltfFiles::addAccessor(file, std::array<float, 2>{0.0F, 2.0F}, "SCALAR", 2);
    file.document["accessors"][times]["min"] = {0.0};
    file.document["accessors"][times]["max"] = {2.0};
    const std::size_t places = GltfFiles::addAccessor(file, std::array<float, 6>{1.0F, 0.0F, 0.0F, 1.0F, 4.0F, 0.0F}, "VEC3", 2);
    core::Json animation = core::Json::object();
    animation["name"] = "Raise";
    animation["samplers"] = core::Json::array({core::Json{{"input", times}, {"output", places}}});
    animation["channels"] = core::Json::array({core::Json{{"sampler", 0}, {"target", {{"node", 1}, {"path", "translation"}}}}});
    file.document["animations"] = core::Json::array({std::move(animation)});
    file.document["extensions"]["KHR_interactivity"]["graphs"] = std::move(graphs);
    return file;
}

GltfFiles::File BehaviorModel::file() {
    // clang-format off
    core::Json house = core::Json::parse(R"({
        "name": "house",
        "types": [{"signature": "float"}, {"signature": "bool"}, {"signature": "float3"}, {"signature": "ref"}, {"signature": "int"}],
        "variables": [{"type": 1, "name": "open"}, {"type": 0, "name": "speed", "value": [2.5]}],
        "events": [
            {"id": "door:open", "values": {"height": {"type": 0, "value": [2]}}},
            {"id": "door:opened", "values": {"by": {"type": 3}, "height": {"type": 0}}},
            {"id": "door:pressed", "values": {"node": {"type": 3}, "point": {"type": 2}, "controller": {"type": 4}}},
            {"id": "door:hover", "values": {"over": {"type": 1}}}
        ],
        "declarations": [
            {"op": "event/receive"},
            {"op": "math/combine3"},
            {"op": "pointer/set"},
            {"op": "variable/set"},
            {"op": "event/send"},
            {"op": "event/onSelect", "extension": "KHR_node_selectability", "outputValueSockets": {"selectedNode": {"type": 3}, "controllerIndex": {"type": 4}, "selectionPoint": {"type": 2}, "selectionRayOrigin": {"type": 2}, "event": {"type": 3}}},
            {"op": "event/onHoverIn", "extension": "KHR_node_hoverability", "outputValueSockets": {"hoveredNode": {"type": 3}, "controllerIndex": {"type": 4}, "event": {"type": 3}}},
            {"op": "event/onHoverOut", "extension": "KHR_node_hoverability", "outputValueSockets": {"hoveredNode": {"type": 3}, "controllerIndex": {"type": 4}, "event": {"type": 3}}}
        ],
        "nodes": [
            {"declaration": 0, "configuration": {"event": {"value": [0]}}, "flows": {"out": {"node": 2}}},
            {"declaration": 1, "values": {"a": {"type": 0, "value": [1]}, "b": {"node": 0, "socket": "height"}, "c": {"type": 0, "value": [0]}}},
            {"declaration": 2, "configuration": {"pointer": {"value": ["/nodes/1/translation"]}, "type": {"value": [2]}}, "values": {"value": {"node": 1}}, "flows": {"out": {"node": 3}}},
            {"declaration": 3, "configuration": {"variables": {"value": [0]}}, "values": {"0": {"type": 1, "value": [true]}}, "flows": {"out": {"node": 4}}},
            {"declaration": 4, "configuration": {"event": {"value": [1]}}, "values": {"by": {"type": 3, "value": ["/nodes/1"]}, "height": {"node": 0, "socket": "height"}}},
            {"declaration": 5, "configuration": {"nodeIndex": {"value": [1]}}, "flows": {"out": {"node": 6}}},
            {"declaration": 4, "configuration": {"event": {"value": [2]}}, "values": {"node": {"node": 5, "socket": "selectedNode"}, "point": {"node": 5, "socket": "selectionPoint"}, "controller": {"node": 5, "socket": "controllerIndex"}}},
            {"declaration": 6, "configuration": {"nodeIndex": {"value": [1]}}, "flows": {"out": {"node": 8}}},
            {"declaration": 4, "configuration": {"event": {"value": [3]}}, "values": {"over": {"type": 1, "value": [true]}}},
            {"declaration": 7, "configuration": {"nodeIndex": {"value": [1]}}, "flows": {"out": {"node": 10}}},
            {"declaration": 4, "configuration": {"event": {"value": [3]}}, "values": {"over": {"type": 1, "value": [false]}}}
        ]
    })");
    core::Json raise = core::Json::parse(R"({
        "name": "raise",
        "types": [{"signature": "float"}, {"signature": "ref"}],
        "declarations": [{"op": "event/onStart"}, {"op": "animation/start"}],
        "nodes": [
            {"declaration": 0, "flows": {"out": {"node": 1}}},
            {"declaration": 1, "values": {"animation": {"type": 1, "value": ["/animations/0"]}, "startTime": {"type": 0, "value": [0]}, "endTime": {"type": 0, "value": [2]}, "speed": {"type": 0, "value": [1]}}}
        ]
    })");
    core::Json broken = core::Json::parse(R"({"name": "broken", "declarations": [{"op": "event/onStart"}], "nodes": [{"declaration": 7}]})");
    // clang-format on
    return build({std::move(house), std::move(raise), std::move(broken)});
}

GltfFiles::File BehaviorModel::customFile() {
    // clang-format off
    core::Json custom = core::Json::parse(R"({
        "name": "custom",
        "types": [{"signature": "float"}, {"signature": "ref"}],
        "events": [{"id": "go"}, {"id": "done", "values": {"result": {"type": 0}}}],
        "declarations": [
            {"op": "event/receive"},
            {"op": "test/run", "extension": "VENDOR_test", "inputValueSockets": {"amount": {"type": 0}, "node": {"type": 1}}, "outputValueSockets": {"result": {"type": 0}}},
            {"op": "event/send"}
        ],
        "nodes": [
            {"declaration": 0, "configuration": {"event": {"value": [0]}}, "flows": {"out": {"node": 1}}},
            {"declaration": 1, "configuration": {"factor": {"value": [2]}}, "values": {"amount": {"type": 0, "value": [3]}, "node": {"type": 1, "value": ["/nodes/1"]}}, "flows": {"out": {"node": 2}}},
            {"declaration": 2, "configuration": {"event": {"value": [1]}}, "values": {"result": {"node": 1, "socket": "result"}}}
        ]
    })");
    // clang-format on
    return build({std::move(custom)});
}

std::map<std::string, std::string> BehaviorModel::getPackageFiles() {
    return getPackageFiles({{std::string(kPath), file()}, {"custom.glb", customFile()}});
}

std::map<std::string, std::string> BehaviorModel::getPackageFiles(const std::map<std::string, GltfFiles::File>& files) {
    std::map<std::string, std::string> package;
    for (const auto& [path, file] : files) {
        const std::vector<std::uint8_t> bytes = GltfFiles::glb(file);
        package.emplace("content/" + path, std::string(bytes.begin(), bytes.end()));
    }

    return package;
}

} // namespace haylen::test
