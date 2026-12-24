#pragma once

#include <memory>
#include <utility>

namespace haylen::terrain3d {

// The asset that a component took a copy of in development. The copy takes every change of the file of the asset until the app edits it, which makes the copy its own.
template <typename Value> class CopiedAsset3D final {
  public:
    CopiedAsset3D() = default;
    CopiedAsset3D(std::shared_ptr<const Value> value, const Value& copy) : asset(std::move(value)), revision(copy.getRevision()) {}

    // Hears of an asset whose file was read again, whichever it is.
    void hear(const std::shared_ptr<Value>& changed, Value& copy) {
        if (asset != changed) {
            return;
        }
        if (copy.getRevision() != revision) {
            asset.reset();
            return;
        }

        copy.assign(*changed);
        revision = copy.getRevision();
    }

  private:
    std::shared_ptr<const Value> asset{};

    // The revision of the copy when it last took the asset.
    decltype(std::declval<const Value&>().getRevision()) revision{};
};

} // namespace haylen::terrain3d
