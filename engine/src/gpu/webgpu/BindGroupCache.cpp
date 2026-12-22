#include "gpu/webgpu/BindGroupCache.hpp"

#include <algorithm>
#include <bit>

#include "haylen/core/Fnv1a.hpp"

namespace haylen::gpu::webgpu {

BindGroupCache::~BindGroupCache() {
    for (const auto& [key, entry] : groups) {
        wgpuBindGroupRelease(entry.group);
    }
}

// The hash of FNV-1a over the layout, the ids and the mip levels of the storage images.
std::size_t BindGroupCache::KeyHash::operator()(const Key& key) const noexcept {
    core::Fnv1a<std::uint64_t> hash;
    hash.mix(static_cast<std::uint64_t>(std::bit_cast<std::uintptr_t>(key.layout)));
    for (const std::uint64_t id : key.buffers) {
        hash.mix(id);
    }

    for (const std::uint64_t id : key.images) {
        hash.mix(id);
    }

    for (std::size_t slot = 0; slot < key.storageImages.size(); ++slot) {
        hash.mix(key.storageImages[slot]);
        hash.mix(static_cast<std::uint64_t>(key.storageLevels[slot]));
    }

    for (const std::uint64_t id : key.samplers) {
        hash.mix(id);
    }

    return static_cast<std::size_t>(hash.getValue());
}

WGPUBindGroup BindGroupCache::find(const Key& key, std::uint64_t frame) noexcept {
    const auto found = groups.find(key);
    if (found == groups.end()) {
        return nullptr;
    }

    found->second.frame = frame;
    return found->second.group;
}

void BindGroupCache::add(const Key& key, WGPUBindGroup group, std::uint64_t frame) {
    groups.emplace(key, Entry{.group = group, .frame = frame});
}

template <typename Matches> void BindGroupCache::forgetWhere(Matches&& matches) noexcept {
    for (auto entry = groups.begin(); entry != groups.end();) {
        if (matches(entry->first, entry->second)) {
            wgpuBindGroupRelease(entry->second.group);
            entry = groups.erase(entry);
        } else {
            ++entry;
        }
    }
}

void BindGroupCache::forgetBuffer(std::uint64_t id) noexcept {
    forgetWhere([id](const Key& key, const Entry&) { return std::ranges::find(key.buffers, id) != key.buffers.end(); });
}

void BindGroupCache::forgetImage(std::uint64_t id) noexcept {
    forgetWhere([id](const Key& key, const Entry&) { return std::ranges::find(key.images, id) != key.images.end() || std::ranges::find(key.storageImages, id) != key.storageImages.end(); });
}

void BindGroupCache::forgetSampler(std::uint64_t id) noexcept {
    forgetWhere([id](const Key& key, const Entry&) { return std::ranges::find(key.samplers, id) != key.samplers.end(); });
}

void BindGroupCache::trim(std::uint64_t frame) noexcept {
    if (frame - lastTrim < kIdleFrames) {
        return;
    }

    lastTrim = frame;
    forgetWhere([frame](const Key&, const Entry& entry) { return frame - entry.frame > kIdleFrames; });
}

std::size_t BindGroupCache::size() const noexcept {
    return groups.size();
}

std::size_t BindGroupCache::capacity() const noexcept {
    return groups.bucket_count();
}

} // namespace haylen::gpu::webgpu
