// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `b1ca7ee9feb1483f088bac34e30b3e406e3e5b21789b8fa0d5e4b59bb9c8b82d`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/gpu/Api.hpp"
#include "haylen/gpu/Windowing.hpp"

namespace haylen::gpu {

// The objects of the graphics API that a GPU device draws with, as the API of the system takes them, such as a pointer or a handle, which a runtime that draws with the same GPU takes, such as the XR runtime of the system when it opens a session. A field that the graphics API of the device does not have is 0.
struct NativeHandles {
    static constexpr std::uint64_t kType = HAYLEN_GPU_NATIVE_HANDLES_TYPE;
    static constexpr std::string_view kTypeName = "haylen.gpu.NativeHandles";

    Api api{};
    std::uint64_t instance{};
    std::uint64_t physicalDevice{};
    std::uint64_t device{};
    std::uint64_t queue{};
    std::uint32_t queueFamily{};
    std::uint32_t queueIndex{};
    Windowing windowing{};
    std::uint64_t display{};
    std::uint64_t config{};
    std::uint64_t context{};
    std::uint64_t drawable{};
    std::uint64_t visual{};
    std::uint64_t adapter{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenGpuNativeHandles toC(const NativeHandles& value) noexcept {
        HaylenGpuNativeHandles result{};
        result.header.type = kType;
        result.header.next = value.next;
        result.api = static_cast<std::uint32_t>(value.api);
        result.instance = value.instance;
        result.physicalDevice = value.physicalDevice;
        result.device = value.device;
        result.queue = value.queue;
        result.queueFamily = value.queueFamily;
        result.queueIndex = value.queueIndex;
        result.windowing = static_cast<std::uint32_t>(value.windowing);
        result.display = value.display;
        result.config = value.config;
        result.context = value.context;
        result.drawable = value.drawable;
        result.visual = value.visual;
        result.adapter = value.adapter;
        return result;
    }
    [[nodiscard]] static NativeHandles fromC(const HaylenGpuNativeHandles& value) noexcept {
        NativeHandles result;
        result.api = static_cast<Api>(value.api);
        result.instance = value.instance;
        result.physicalDevice = value.physicalDevice;
        result.device = value.device;
        result.queue = value.queue;
        result.queueFamily = value.queueFamily;
        result.queueIndex = value.queueIndex;
        result.windowing = static_cast<Windowing>(value.windowing);
        result.display = value.display;
        result.config = value.config;
        result.context = value.context;
        result.drawable = value.drawable;
        result.visual = value.visual;
        result.adapter = value.adapter;
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::gpu
