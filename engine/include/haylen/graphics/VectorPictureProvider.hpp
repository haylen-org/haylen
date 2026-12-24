// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `6d614283be9f384a7de1ce520935f1fd2763d013f7327bf39c37e578b587c4b0`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/graphics/VectorPictureClient.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics {

// The base of an implementation of `haylen.graphics.VectorPicture`, whose object fills the table of the contract with the functions of the class.
class VectorPictureProvider {
  public:
    virtual ~VectorPictureProvider() = default;

    VectorPictureProvider(const VectorPictureProvider&) = delete;
    VectorPictureProvider& operator=(const VectorPictureProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] VectorPictureClient getClient() noexcept {
        return VectorPictureClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static VectorPictureProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<VectorPictureProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual haylen::math::Vec2 getSize() noexcept = 0;
    virtual void rasterize(float scale, std::int32_t width, std::int32_t height, varn_dataview* target) = 0;
    virtual void listAreas(float tolerance, HaylenSink outlines) = 0;
    virtual void release() noexcept = 0;

  protected:
    VectorPictureProvider() = default;

  private:
    static HaylenVec2 getSizeEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<VectorPictureProvider*>(self)->getSize()); });
    }

    static HaylenResult rasterizeEntry(void* self, float scale, int32_t width, int32_t height, varn_dataview* target, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<VectorPictureProvider*>(self)->rasterize(scale, width, height, target); });
    }

    static HaylenResult listAreasEntry(void* self, float tolerance, HaylenSink outlines, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<VectorPictureProvider*>(self)->listAreas(tolerance, outlines); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<VectorPictureProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenGraphicsVectorPictureTable& getTable() noexcept {
        static constexpr HaylenGraphicsVectorPictureTable table{.getSize = &VectorPictureProvider::getSizeEntry, .rasterize = &VectorPictureProvider::rasterizeEntry, .listAreas = &VectorPictureProvider::listAreasEntry, .release = &VectorPictureProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::graphics
