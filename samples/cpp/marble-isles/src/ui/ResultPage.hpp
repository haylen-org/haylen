#pragma once

#include "play/Run.hpp"
#include "ui/Page.hpp"

namespace marble {

// What a finished run earned: a star for the end, one for every coin and one for a fast time, which light up one after the other.
class ResultPage final : public Page {
  public:
    ResultPage(haylen::core::Engine& owner, const Run& finished, bool fastest, bool next) noexcept : Page(owner), run(finished), isFastest(fastest), hasNext(next) {}

    void update(haylen::core::Engine& owner, float seconds) override;

  protected:
    [[nodiscard]] haylen::core::Json makeTree() override;

  private:
    // The seconds between two stars.
    static constexpr float kPace = 0.45F;

    [[nodiscard]] static haylen::core::Json makeGoal(int number, const haylen::core::Json& text, const std::string& value);
    [[nodiscard]] bool isEarned(int number) const noexcept;

    Run run;
    bool isFastest = false;
    bool hasNext = false;
    float time = 0.0F;
    int shown = 0;
};

} // namespace marble
