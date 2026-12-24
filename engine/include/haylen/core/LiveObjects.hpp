#pragma once

#include <memory>
#include <utility>
#include <vector>

namespace haylen::core {

// The objects of one type that a plugin follows without owning them, such as the emitters that Lua creates, each for as long as something else holds it.
template <typename T> class LiveObjects final {
  public:
    // The objects that ended leave whenever the list would grow, so following stays cheap however many objects come and go.
    void add(const std::shared_ptr<T>& object) {
        if (objects.size() == objects.capacity()) {
            std::erase_if(objects, [](const std::weak_ptr<T>& known) { return known.expired(); });
        }

        objects.push_back(object);
    }

    // Whether an object that still lives answers the predicate.
    template <typename Predicate> [[nodiscard]] bool any(Predicate predicate) const {
        for (const std::weak_ptr<T>& known : objects) {
            if (const std::shared_ptr<T> object = known.lock(); object && predicate(*object)) {
                return true;
            }
        }

        return false;
    }

    // Visits every object that still lives, from a snapshot whose memory the next visit reuses, so a visit that adds objects or visits them again never disturbs the walk.
    template <typename Visit> void forEach(Visit visit) {
        std::vector<std::weak_ptr<T>> visited = std::exchange(snapshot, {});
        visited.assign(objects.begin(), objects.end());
        for (const std::weak_ptr<T>& known : visited) {
            if (const std::shared_ptr<T> object = known.lock()) {
                visit(*object);
            }
        }

        visited.clear();
        snapshot = std::move(visited);
    }

    // The objects that still live, for a caller that hands them on.
    [[nodiscard]] std::vector<std::shared_ptr<T>> getObjects() const {
        std::vector<std::shared_ptr<T>> living;
        for (const std::weak_ptr<T>& known : objects) {
            if (std::shared_ptr<T> object = known.lock()) {
                living.push_back(std::move(object));
            }
        }

        return living;
    }

    void clear() noexcept {
        objects.clear();
        snapshot.clear();
    }

  private:
    std::vector<std::weak_ptr<T>> objects;
    std::vector<std::weak_ptr<T>> snapshot;
};

} // namespace haylen::core
