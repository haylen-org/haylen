#include "runtime/openxr/Models.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "gpu/openxr/Results.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Log.hpp"
#include "runtime/openxr/Conversions.hpp"
#include "runtime/openxr/Profiles.hpp"

namespace haylen::platform::openxr {

bool Models::isOffered(const Instance& instance) noexcept {
    return instance.hasExtension(XR_EXT_RENDER_MODEL_EXTENSION_NAME) && instance.hasExtension(XR_EXT_INTERACTION_RENDER_MODEL_EXTENSION_NAME);
}

Models::Models(const Instance& instance, XrSession owner) : session(owner) {
    instance.findFunction("xrCreateRenderModelEXT", createModel, "find the functions of its models of controllers");
    instance.findFunction("xrDestroyRenderModelEXT", destroyModel, "find the functions of its models of controllers");
    instance.findFunction("xrGetRenderModelPropertiesEXT", getProperties, "find the functions of its models of controllers");
    instance.findFunction("xrCreateRenderModelSpaceEXT", createSpace, "find the functions of its models of controllers");
    instance.findFunction("xrCreateRenderModelAssetEXT", createAsset, "find the functions of its models of controllers");
    instance.findFunction("xrDestroyRenderModelAssetEXT", destroyAsset, "find the functions of its models of controllers");
    instance.findFunction("xrGetRenderModelAssetDataEXT", getAssetData, "find the functions of its models of controllers");
    instance.findFunction("xrGetRenderModelAssetPropertiesEXT", getAssetProperties, "find the functions of its models of controllers");
    instance.findFunction("xrGetRenderModelStateEXT", getState, "find the functions of its models of controllers");
    instance.findFunction("xrEnumerateInteractionRenderModelIdsEXT", enumerateIds, "find the functions of its models of controllers");
    instance.findFunction("xrGetRenderModelPoseTopLevelUserPathEXT", getUserPath, "find the functions of its models of controllers");
    for (std::size_t index = 0; index < hands.size(); ++index) {
        hands[index] = instance.toPath(Profiles::kHands[index]);
    }
}

Models::~Models() {
    drop();
}

void Models::request(std::vector<std::string> value) {
    extensions = std::move(value);
    extensionNames.clear();
    for (const std::string& extension : extensions) {
        extensionNames.push_back(extension.c_str());
    }

    drop();
    requested = true;
    stale = true;
}

void Models::read(XrSpace space, XrTime time) {
    if (!requested) {
        return;
    }

    if (stale) {
        list();
    }

    for (Entry& entry : entries) {
        XrSpaceLocation located{.type = XR_TYPE_SPACE_LOCATION, .next = nullptr, .locationFlags = 0, .pose = Conversions::kIdentity};
        gpu::openxr::Results::check(xrLocateSpace(entry.space.get(), space, time, &located), "locate a model of a controller");
        entry.location = Conversions::toLocation(located.locationFlags, located.pose, entry.location.pose);

        const XrRenderModelStateGetInfoEXT info{.type = XR_TYPE_RENDER_MODEL_STATE_GET_INFO_EXT, .next = nullptr, .displayTime = time};
        XrRenderModelStateEXT state{.type = XR_TYPE_RENDER_MODEL_STATE_EXT, .next = nullptr, .nodeStateCount = static_cast<std::uint32_t>(entry.states.size()), .nodeStates = entry.states.data()};
        gpu::openxr::Results::check(getState(entry.model, &info, &state), "tell the state of a model of a controller");
    }
}

// The list keeps the models that stay, so their files and spaces outlive a change of the other controllers.
void Models::list() {
    const XrInteractionRenderModelIdsEnumerateInfoEXT info{.type = XR_TYPE_INTERACTION_RENDER_MODEL_IDS_ENUMERATE_INFO_EXT, .next = nullptr};
    std::uint32_t count = 0;
    gpu::openxr::Results::check(enumerateIds(session, &info, 0, &count, nullptr), "list the models of the controllers");
    ids.resize(count);
    gpu::openxr::Results::check(enumerateIds(session, &info, count, &count, ids.data()), "list the models of the controllers");
    ids.resize(count);
    stale = false;

    std::vector<Entry> kept;
    for (const XrRenderModelIdEXT id : ids) {
        const auto known = std::ranges::find(entries, id, &Entry::id);
        if (known != entries.end()) {
            kept.push_back(std::move(*known));
            known->model = XR_NULL_HANDLE;
            known->asset = XR_NULL_HANDLE;
            continue;
        }

        Entry entry;
        entry.id = id;
        if (make(entry)) {
            kept.push_back(std::move(entry));
        } else {
            destroy(entry);
        }
    }

    for (Entry& gone : entries) {
        destroy(gone);
    }

    entries = std::move(kept);
}

// A runtime that has only a file that needs an extension of glTF that the app does not read leaves the model out, so the controller shows the model of the engine.
bool Models::make(Entry& entry) {
    const XrRenderModelCreateInfoEXT info{.type = XR_TYPE_RENDER_MODEL_CREATE_INFO_EXT, .next = nullptr, .renderModelId = entry.id, .gltfExtensionCount = static_cast<std::uint32_t>(extensionNames.size()), .gltfExtensions = extensionNames.data()};
    const XrResult created = createModel(session, &info, &entry.model);
    if (created == XR_ERROR_RENDER_MODEL_GLTF_EXTENSION_REQUIRED_EXT) {
        core::Log::warning("The OpenXR runtime has a model of a controller only in a file of glTF that needs an extension that Haylen does not read, so the controller shows the model of Haylen.");
        return false;
    }

    gpu::openxr::Results::check(created, "make a model of a controller");

    const XrRenderModelPropertiesGetInfoEXT propertiesInfo{.type = XR_TYPE_RENDER_MODEL_PROPERTIES_GET_INFO_EXT, .next = nullptr};
    XrRenderModelPropertiesEXT properties{.type = XR_TYPE_RENDER_MODEL_PROPERTIES_EXT, .next = nullptr, .cacheId = {}, .animatableNodeCount = 0};
    gpu::openxr::Results::check(getProperties(entry.model, &propertiesInfo, &properties), "tell the properties of a model of a controller");

    const XrRenderModelSpaceCreateInfoEXT spaceInfo{.type = XR_TYPE_RENDER_MODEL_SPACE_CREATE_INFO_EXT, .next = nullptr, .renderModel = entry.model};
    XrSpace space = XR_NULL_HANDLE;
    gpu::openxr::Results::check(createSpace(session, &spaceInfo, &space), "place a model of a controller");
    entry.space = Handle<XrSpace, &xrDestroySpace>(space);

    const XrRenderModelAssetCreateInfoEXT assetInfo{.type = XR_TYPE_RENDER_MODEL_ASSET_CREATE_INFO_EXT, .next = nullptr, .cacheId = properties.cacheId};
    gpu::openxr::Results::check(createAsset(session, &assetInfo, &entry.asset), "read the file of a model of a controller");
    entry.states.assign(properties.animatableNodeCount, XrRenderModelNodeStateEXT{.nodePose = Conversions::kIdentity, .isVisible = XR_TRUE});
    readNames(entry);

    const XrInteractionRenderModelTopLevelUserPathGetInfoEXT pathInfo{.type = XR_TYPE_INTERACTION_RENDER_MODEL_TOP_LEVEL_USER_PATH_GET_INFO_EXT, .next = nullptr, .topLevelUserPathCount = static_cast<std::uint32_t>(hands.size()), .topLevelUserPaths = hands.data()};
    XrPath path = XR_NULL_PATH;
    gpu::openxr::Results::check(getUserPath(entry.model, &pathInfo, &path), "tell the hand of a model of a controller");
    for (std::size_t index = 0; index < hands.size(); ++index) {
        if (path == hands[index]) {
            entry.handedness = Profiles::kHandedness[index];
        }
    }

    return true;
}

// The names of the nodes that move come in the order of their states.
void Models::readNames(Entry& entry) const {
    std::vector<XrRenderModelAssetNodePropertiesEXT> properties(entry.states.size());
    const XrRenderModelAssetPropertiesGetInfoEXT info{.type = XR_TYPE_RENDER_MODEL_ASSET_PROPERTIES_GET_INFO_EXT, .next = nullptr};
    XrRenderModelAssetPropertiesEXT read{.type = XR_TYPE_RENDER_MODEL_ASSET_PROPERTIES_EXT, .next = nullptr, .nodePropertyCount = static_cast<std::uint32_t>(properties.size()), .nodeProperties = properties.data()};
    gpu::openxr::Results::check(getAssetProperties(entry.asset, &info, &read), "name the nodes of a model of a controller");

    entry.names.clear();
    for (const XrRenderModelAssetNodePropertiesEXT& node : properties) {
        const std::string_view name(node.uniqueName, sizeof(node.uniqueName));
        entry.names.emplace_back(name.substr(0, name.find('\0')));
    }
}

void Models::destroy(Entry& entry) const noexcept {
    entry.space.reset();
    if (entry.asset != XR_NULL_HANDLE) {
        destroyAsset(std::exchange(entry.asset, XR_NULL_HANDLE));
    }

    if (entry.model != XR_NULL_HANDLE) {
        destroyModel(std::exchange(entry.model, XR_NULL_HANDLE));
    }
}

void Models::drop() noexcept {
    for (Entry& entry : entries) {
        destroy(entry);
    }

    entries.clear();
    stale = requested;
}

haylen::xr::SessionClient::Model Models::getModel(std::uint32_t index) const {
    if (index >= entries.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The OpenXR runtime has no model of a controller at place " + std::to_string(index) + ".");
    }

    const Entry& entry = entries[index];
    return {.id = entry.id, .handedness = entry.handedness, .location = entry.location, .nodeCount = static_cast<std::uint32_t>(entry.states.size())};
}

// The file stays with its model, so a second read costs nothing.
std::span<const std::byte> Models::getData(std::uint64_t model) {
    Entry& entry = entries[find(model)];
    if (!entry.data.empty()) {
        return entry.data;
    }

    const XrRenderModelAssetDataGetInfoEXT info{.type = XR_TYPE_RENDER_MODEL_ASSET_DATA_GET_INFO_EXT, .next = nullptr};
    XrRenderModelAssetDataEXT data{.type = XR_TYPE_RENDER_MODEL_ASSET_DATA_EXT, .next = nullptr, .bufferCapacityInput = 0, .bufferCountOutput = 0, .buffer = nullptr};
    gpu::openxr::Results::check(getAssetData(entry.asset, &info, &data), "read the file of a model of a controller");
    std::vector<std::byte> bytes(data.bufferCountOutput);
    data.bufferCapacityInput = static_cast<std::uint32_t>(bytes.size());
    data.buffer = reinterpret_cast<std::uint8_t*>(bytes.data());
    gpu::openxr::Results::check(getAssetData(entry.asset, &info, &data), "read the file of a model of a controller");
    bytes.resize(data.bufferCountOutput);
    entry.data = std::move(bytes);
    return entry.data;
}

std::string_view Models::getNodeName(std::uint64_t model, std::uint32_t node) const {
    const Entry& entry = entries[find(model)];
    if (node >= entry.names.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The model of a controller has " + std::to_string(entry.names.size()) + " nodes that move.");
    }

    return entry.names[node];
}

haylen::xr::SessionClient::ModelNode Models::getNode(std::uint64_t model, std::uint32_t node) const {
    const Entry& entry = entries[find(model)];
    if (node >= entry.states.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The model of a controller has " + std::to_string(entry.states.size()) + " nodes that move.");
    }

    const XrRenderModelNodeStateEXT& state = entry.states[node];
    return {.visible = state.isVisible == XR_TRUE, .pose = Conversions::toPose(state.nodePose)};
}

std::size_t Models::find(std::uint64_t model) const {
    const auto found = std::ranges::find(entries, model, &Entry::id);
    if (found == entries.end()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The OpenXR runtime no longer offers the model of a controller " + std::to_string(model) + ".");
    }

    return static_cast<std::size_t>(found - entries.begin());
}

} // namespace haylen::platform::openxr
