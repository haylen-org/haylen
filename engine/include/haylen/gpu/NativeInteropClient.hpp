// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `3efc4b2cb487bcd75afbf2165cf17bd19e497835923f76341566d03cf41ed891`.
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/gpu/NativeHandles.hpp"

namespace haylen::gpu {

// The client of the service `haylen.gpu.NativeInterop`, which calls the table of its provider. The objects of the graphics API behind the GPU device and its images and buffers, and the native scopes that hand a plugin the commands of the frame, so a plugin records commands of the graphics API itself, such as an SDK that scales the image of a frame, a runtime of XR or the draws of a middleware of interfaces. An image or a buffer is named by the id that the services of the engine hand plugins with it. A scope between passes moves each image and buffer that it uses into the state of the graphics API that it asks for and takes back the states that the plugin leaves them in, while a scope inside a pass, such as the pass that the composer hands a frame source in `composite`, uses none and keeps the attachments of the pass. The states are a `VkImageLayout` on Vulkan and a `D3D12_RESOURCE_STATES` on Direct3D 12, and every other graphics API ignores them.
class NativeInteropClient final {
  public:
    // The native object of an image and the state it rests in between the calls of the device.
    struct Image {
        static constexpr std::uint64_t kType = HAYLEN_GPU_NATIVE_INTEROP_IMAGE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.NativeInterop.Image";

        std::uint64_t handle{};
        std::uint32_t format{};
        std::uint32_t state{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuNativeInteropImage toC(const Image& value) noexcept {
            HaylenGpuNativeInteropImage result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.handle = value.handle;
            result.format = value.format;
            result.state = value.state;
            return result;
        }
        [[nodiscard]] static Image fromC(const HaylenGpuNativeInteropImage& value) noexcept {
            Image result;
            result.handle = value.handle;
            result.format = value.format;
            result.state = value.state;
            result.next = value.header.next;
            return result;
        }
    };

    // The native object of a buffer, where the buffer starts in it and the state it holds.
    struct Buffer {
        static constexpr std::uint64_t kType = HAYLEN_GPU_NATIVE_INTEROP_BUFFER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.NativeInterop.Buffer";

        std::uint64_t handle{};
        std::uint64_t offset{};
        std::uint32_t state{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuNativeInteropBuffer toC(const Buffer& value) noexcept {
            HaylenGpuNativeInteropBuffer result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.handle = value.handle;
            result.offset = value.offset;
            result.state = value.state;
            return result;
        }
        [[nodiscard]] static Buffer fromC(const HaylenGpuNativeInteropBuffer& value) noexcept {
            Buffer result;
            result.handle = value.handle;
            result.offset = value.offset;
            result.state = value.state;
            result.next = value.header.next;
            return result;
        }
    };

    // An image or a buffer that a native scope uses, with the state that the scope asks for it as it begins or leaves it in as it ends.
    struct Use {
        static constexpr std::uint64_t kType = HAYLEN_GPU_NATIVE_INTEROP_USE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.NativeInterop.Use";

        std::uint64_t image{};
        std::uint64_t buffer{};
        std::uint32_t state{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuNativeInteropUse toC(const Use& value) noexcept {
            HaylenGpuNativeInteropUse result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.image = value.image;
            result.buffer = value.buffer;
            result.state = value.state;
            return result;
        }
        [[nodiscard]] static Use fromC(const HaylenGpuNativeInteropUse& value) noexcept {
            Use result;
            result.image = value.image;
            result.buffer = value.buffer;
            result.state = value.state;
            result.next = value.header.next;
            return result;
        }
    };

    // What a native scope hands the plugin. Every field is 0 where the frame records nothing, such as on a lost device or in a pass into a window that shows nothing, where the plugin records nothing either.
    struct Scope {
        static constexpr std::uint64_t kType = HAYLEN_GPU_NATIVE_INTEROP_SCOPE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.NativeInterop.Scope";

        std::uint64_t commands{};
        std::uint64_t encoder{};
        std::uint64_t target{};
        std::uint32_t colorFormat{};
        std::uint32_t depthFormat{};
        std::uint32_t samples{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuNativeInteropScope toC(const Scope& value) noexcept {
            HaylenGpuNativeInteropScope result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.commands = value.commands;
            result.encoder = value.encoder;
            result.target = value.target;
            result.colorFormat = value.colorFormat;
            result.depthFormat = value.depthFormat;
            result.samples = value.samples;
            return result;
        }
        [[nodiscard]] static Scope fromC(const HaylenGpuNativeInteropScope& value) noexcept {
            Scope result;
            result.commands = value.commands;
            result.encoder = value.encoder;
            result.target = value.target;
            result.colorFormat = value.colorFormat;
            result.depthFormat = value.depthFormat;
            result.samples = value.samples;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.gpu.NativeInterop";
    static constexpr std::string_view kAbsent = "This app has no GPU device.";

    NativeInteropClient() = default;
    explicit NativeInteropClient(HaylenObject object) noexcept : table(static_cast<const HaylenGpuNativeInteropTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] NativeHandles getHandles() const noexcept {
        if (table == nullptr) {
            return {};
        }
        HaylenGpuNativeHandles result{};
        table->getHandles(self, &result);
        return NativeHandles::fromC(result);
    }

    [[nodiscard]] NativeInteropClient::Image getImage(std::uint64_t image) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenGpuNativeInteropImage result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getImage(self, image, &result, failure.getError());
        failure.check(code, kName, "getImage");
        return NativeInteropClient::Image::fromC(result);
    }

    [[nodiscard]] NativeInteropClient::Buffer getBuffer(std::uint64_t buffer) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenGpuNativeInteropBuffer result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBuffer(self, buffer, &result, failure.getError());
        failure.check(code, kName, "getBuffer");
        return NativeInteropClient::Buffer::fromC(result);
    }

    [[nodiscard]] NativeInteropClient::Scope beginScope(std::span<const HaylenGpuNativeInteropUse> uses) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenGpuNativeInteropScope result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->beginScope(self, uses.data(), uses.size(), &result, failure.getError());
        failure.check(code, kName, "beginScope");
        return NativeInteropClient::Scope::fromC(result);
    }

    void endScope(std::span<const HaylenGpuNativeInteropUse> left) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->endScope(self, left.data(), left.size(), failure.getError());
        failure.check(code, kName, "endScope");
    }

  private:
    const HaylenGpuNativeInteropTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gpu
