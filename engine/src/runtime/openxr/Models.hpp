#pragma once

#include <openxr/openxr.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/xr/SessionClient.hpp"
#include "runtime/openxr/Handle.hpp"
#include "runtime/openxr/Instance.hpp"

namespace haylen::platform::openxr {

// The models of the controllers that the runtime draws, through `XR_EXT_render_model` and `XR_EXT_interaction_render_model`. The runtime lists the models of the controllers that the person holds once the actions synced, and tells when the list changes, which the next frame reads again. Each model is a file of glTF of the runtime with the nodes that move, such as the trigger and the buttons, whose states the runtime gives for each frame in the order of their names, and a space at its root, which the frame locates in the space of the session. A model whose file needs an extension of glTF that the app does not read stays out of the list, with a warning that names it.
class Models final {
  public:
    // Whether the runtime offers the models of the controllers.
    [[nodiscard]] static bool isOffered(const Instance& instance) noexcept;

    // Throws `std::runtime_error` with a sentence for a runtime that lacks the functions of its extensions.
    Models(const Instance& instance, XrSession owner);
    ~Models();

    Models(const Models&) = delete;
    Models& operator=(const Models&) = delete;

    // Starts reporting the models, in files that need no extension of glTF but those named, from the next frame whose actions synced on.
    void request(std::vector<std::string> extensions);

    // Reads the list again at the next frame, after the runtime told that it changed.
    void change() noexcept {
        stale = true;
    }

    // Reads the models and the states of their nodes at the moment that the frame shows, in the space of the session, once the actions of the frame synced.
    void read(XrSpace space, XrTime time);

    // Takes out every model, such as when the session stops running.
    void drop() noexcept;

    [[nodiscard]] std::uint32_t getCount() const noexcept {
        return static_cast<std::uint32_t>(entries.size());
    }

    // Throws `core::ContractError` for a place past the models.
    [[nodiscard]] haylen::xr::SessionClient::Model getModel(std::uint32_t index) const;

    // Throws `core::ContractError` for a model that the runtime does not offer, and `std::runtime_error` for a runtime that fails to give its file.
    [[nodiscard]] std::span<const std::byte> getData(std::uint64_t model);

    // Throw `core::ContractError` for a model that the runtime does not offer or a node past its nodes that move.
    [[nodiscard]] std::string_view getNodeName(std::uint64_t model, std::uint32_t node) const;
    [[nodiscard]] haylen::xr::SessionClient::ModelNode getNode(std::uint64_t model, std::uint32_t node) const;

  private:
    // A model of the runtime with the space at its root, its asset, which holds its file and the names of its nodes, and the states of its nodes in the frame. The models list destroys the handles of the runtime, so a model that moves to another place leaves no handle behind.
    struct Entry {
        XrRenderModelIdEXT id = XR_NULL_RENDER_MODEL_ID_EXT;
        XrRenderModelEXT model = XR_NULL_HANDLE;
        XrRenderModelAssetEXT asset = XR_NULL_HANDLE;
        Handle<XrSpace, &xrDestroySpace> space;
        haylen::xr::SessionClient::Handedness handedness = haylen::xr::SessionClient::Handedness::None;
        haylen::xr::SessionClient::Location location{};
        std::vector<std::string> names;
        std::vector<XrRenderModelNodeStateEXT> states;
        std::vector<std::byte> data;
    };

    void list();
    [[nodiscard]] bool make(Entry& entry);
    void readNames(Entry& entry) const;
    void destroy(Entry& entry) const noexcept;
    [[nodiscard]] std::size_t find(std::uint64_t model) const;

    XrSession session;
    std::array<XrPath, 2> hands{};
    PFN_xrCreateRenderModelEXT createModel = nullptr;
    PFN_xrDestroyRenderModelEXT destroyModel = nullptr;
    PFN_xrGetRenderModelPropertiesEXT getProperties = nullptr;
    PFN_xrCreateRenderModelSpaceEXT createSpace = nullptr;
    PFN_xrCreateRenderModelAssetEXT createAsset = nullptr;
    PFN_xrDestroyRenderModelAssetEXT destroyAsset = nullptr;
    PFN_xrGetRenderModelAssetDataEXT getAssetData = nullptr;
    PFN_xrGetRenderModelAssetPropertiesEXT getAssetProperties = nullptr;
    PFN_xrGetRenderModelStateEXT getState = nullptr;
    PFN_xrEnumerateInteractionRenderModelIdsEXT enumerateIds = nullptr;
    PFN_xrGetRenderModelPoseTopLevelUserPathEXT getUserPath = nullptr;
    std::vector<std::string> extensions;
    std::vector<const char*> extensionNames;
    std::vector<XrRenderModelIdEXT> ids;
    std::vector<Entry> entries;
    bool requested = false;
    bool stale = false;
};

} // namespace haylen::platform::openxr
