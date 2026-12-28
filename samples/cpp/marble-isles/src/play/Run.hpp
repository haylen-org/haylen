#pragma once

#include <cstddef>

namespace marble {

// One try at a course: its clock, which starts as the marble does, its coins and how it ended.
class Run final {
  public:
    Run(std::size_t coinCount, float parSeconds) noexcept : total(coinCount), par(parSeconds) {}

    void start() noexcept {
        running = true;
    }
    void stop() noexcept {
        running = false;
    }
    void takeCoin() noexcept {
        ++coins;
    }
    void update(float seconds) noexcept {
        time += running ? seconds : 0.0F;
    }

    [[nodiscard]] float getTime() const noexcept {
        return time;
    }
    [[nodiscard]] float getPar() const noexcept {
        return par;
    }
    [[nodiscard]] std::size_t getCoins() const noexcept {
        return coins;
    }
    [[nodiscard]] std::size_t getCoinTotal() const noexcept {
        return total;
    }

    // The two stars that a run earns besides the one for its end.
    [[nodiscard]] bool hasEveryCoin() const noexcept {
        return coins == total;
    }
    [[nodiscard]] bool isFast() const noexcept {
        return time <= par;
    }

  private:
    std::size_t total = 0;
    std::size_t coins = 0;
    float par = 0.0F;
    float time = 0.0F;
    bool running = false;
};

} // namespace marble
