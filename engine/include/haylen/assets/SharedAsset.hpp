#pragma once

#include <memory>
#include <utility>

namespace haylen::assets {

// The base of an object that the loads of an asset type hand out behind a `std::shared_ptr` and that others take by its address, such as a skeleton that a plugin hands to a character. The asset cache holds each asset through a pointer of its own, which tells when nothing holds the asset any more, so `shared_from_this` of a loaded object returns that pointer: whoever takes the object keeps the asset loaded, hot reload reaches it, and the next load finds it. An object that no load made shares itself as `std::enable_shared_from_this` does.
template <typename T> class SharedAsset : public std::enable_shared_from_this<T> {
  public:
    [[nodiscard]] std::shared_ptr<T> shared_from_this() {
        return share(std::enable_shared_from_this<T>::shared_from_this(), static_cast<T*>(this));
    }
    [[nodiscard]] std::shared_ptr<const T> shared_from_this() const {
        return share(std::enable_shared_from_this<T>::shared_from_this(), static_cast<const T*>(this));
    }

    // Takes the pointer that the cache holds the asset through, on the frame thread as the load makes the asset, before anything else shares the object.
    void setHolder(const std::shared_ptr<void>& value) noexcept {
        holder = value;
    }

  protected:
    SharedAsset() = default;
    ~SharedAsset() = default;

    // A copy is an object of its own, which no load made.
    SharedAsset(const SharedAsset&) noexcept : std::enable_shared_from_this<T>() {}
    SharedAsset& operator=(const SharedAsset&) noexcept {
        return *this;
    }

  private:
    template <typename Object> [[nodiscard]] std::shared_ptr<Object> share(std::shared_ptr<Object> own, Object* object) const {
        const std::shared_ptr<void> held = holder.lock();
        return held ? std::shared_ptr<Object>(held, object) : std::move(own);
    }

    std::weak_ptr<void> holder;
};

} // namespace haylen::assets
