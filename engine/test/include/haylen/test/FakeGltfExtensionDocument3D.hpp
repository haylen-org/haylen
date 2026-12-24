// The command "haylen engine contract" generates this file from `engine/contract/gltf.json`, and the digest of the rest of the file is `6583aa0f7ac087b9d756d5e4e092f6e5411d3f23cbf8e220be72720a4b3a1ca7`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/gltf/ExtensionDocument3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.gltf.ExtensionDocument3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGltfExtensionDocument3D final : public haylen::gltf::ExtensionDocument3DProvider {
  public:
    struct Answers {
        std::function<std::string_view()> getFile;
        std::function<std::span<const std::byte>(std::uint64_t bufferView)> getBytes;
        std::function<haylen::gltf::ExtensionDocument3DClient::Accessor(std::uint64_t accessor)> getAccessor;
        std::function<std::int64_t(std::uint64_t mesh, std::uint64_t primitive)> getIndices;
        std::function<void(std::uint64_t mesh, std::uint64_t primitive, HaylenSink attributes)> listAttributes;
        std::function<void(std::uint64_t accessor, varn_dataview* target)> readFloats;
        std::function<std::uint64_t(std::span<const std::byte> bytes, std::uint32_t byteStride)> addBufferView;
        std::function<void(std::uint64_t accessor, std::uint64_t bufferView, std::uint64_t byteOffset)> setAccessorView;
        std::function<void(const haylen::core::Variant& data)> setData;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view getFile() noexcept override {
        calls.emplace_back("getFile");
        if (answers.getFile) {
            return answers.getFile();
        }
        return {};
    }

    [[nodiscard]] std::span<const std::byte> getBytes(std::uint64_t bufferView) override {
        calls.emplace_back("getBytes");
        if (answers.getBytes) {
            return answers.getBytes(bufferView);
        }
        return {};
    }

    [[nodiscard]] haylen::gltf::ExtensionDocument3DClient::Accessor getAccessor(std::uint64_t accessor) override {
        calls.emplace_back("getAccessor");
        if (answers.getAccessor) {
            return answers.getAccessor(accessor);
        }
        return {};
    }

    [[nodiscard]] std::int64_t getIndices(std::uint64_t mesh, std::uint64_t primitive) override {
        calls.emplace_back("getIndices");
        if (answers.getIndices) {
            return answers.getIndices(mesh, primitive);
        }
        return {};
    }

    void listAttributes(std::uint64_t mesh, std::uint64_t primitive, HaylenSink attributes) override {
        calls.emplace_back("listAttributes");
        if (answers.listAttributes) {
            answers.listAttributes(mesh, primitive, attributes);
        }
    }

    void readFloats(std::uint64_t accessor, varn_dataview* target) override {
        calls.emplace_back("readFloats");
        if (answers.readFloats) {
            answers.readFloats(accessor, target);
        }
    }

    [[nodiscard]] std::uint64_t addBufferView(std::span<const std::byte> bytes, std::uint32_t byteStride) override {
        calls.emplace_back("addBufferView");
        if (answers.addBufferView) {
            return answers.addBufferView(bytes, byteStride);
        }
        return {};
    }

    void setAccessorView(std::uint64_t accessor, std::uint64_t bufferView, std::uint64_t byteOffset) override {
        calls.emplace_back("setAccessorView");
        if (answers.setAccessorView) {
            answers.setAccessorView(accessor, bufferView, byteOffset);
        }
    }

    void setData(const haylen::core::Variant& data) override {
        calls.emplace_back("setData");
        if (answers.setData) {
            answers.setData(data);
        }
    }
};

} // namespace haylen::test
