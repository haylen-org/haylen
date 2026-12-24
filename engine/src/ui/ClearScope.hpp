#pragma once

#include <vector>

namespace haylen::ui {

// Empties a list that a walk filled once the scope ends, also when a script of the walk fails, so the list never keeps an object alive that left meanwhile, and keeps its storage for the next walk.
template <typename T> class ClearScope final {
  public:
    explicit ClearScope(std::vector<T>& list) noexcept : cleared(list) {}
    ~ClearScope() {
        cleared.clear();
    }

    ClearScope(const ClearScope&) = delete;
    ClearScope& operator=(const ClearScope&) = delete;

  private:
    std::vector<T>& cleared;
};

} // namespace haylen::ui
