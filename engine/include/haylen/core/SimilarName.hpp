#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>

namespace haylen::core {

// Finds the name that a person most likely meant when they wrote one that does not exist, so an error ends with the right one, such as `The type "haylen.Node2D" has no member "setPosition". Did you mean "position"?`.
class SimilarName final {
  public:
    explicit SimilarName(std::string_view name);

    // Compares the name with every one of a list, where `read` gives the name of an item that is no text.
    template <typename Names, typename Read = std::identity> SimilarName(std::string_view name, const Names& names, Read read = {}) : SimilarName(name) {
        for (const auto& item : names) {
            offer(std::invoke(read, item));
        }
    }

    // Keeps the candidate when it is closer to the name than every one before it.
    void offer(std::string_view candidate);

    // The question that ends the error with the space before it, or an empty text while no candidate is close.
    [[nodiscard]] std::string getQuestion() const;

    // The question for the closest name of a list, which `read` reads as the constructor does.
    template <typename Names, typename Read = std::identity> [[nodiscard]] static std::string ask(std::string_view name, const Names& names, Read read = {}) {
        return SimilarName(name, names, read).getQuestion();
    }

  private:
    // A longer name is no slip of a person, so it is compared with nothing.
    static constexpr std::size_t kLongestName = 64;

    // The changes of letters that still read as the same word: one for every three letters.
    static constexpr std::size_t kLettersPerChange = 3;

    // The name in small letters and without the verb it starts with, so `setPosition` finds `position` and `createBody` finds `addBody`.
    [[nodiscard]] static std::string normalize(std::string_view name);

    // The fewest letters to add, remove, replace or swap with their neighbor that turn one text into the other.
    [[nodiscard]] static std::size_t countChanges(std::string_view from, std::string_view to);

    std::string wanted;
    std::string closest;
    std::size_t changes = 0;
};

} // namespace haylen::core
