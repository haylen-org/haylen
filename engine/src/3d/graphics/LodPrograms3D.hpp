#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

namespace haylen::graphics3d {

// The programs that the levels of detail of one view fade through, by the keys that the renderer gives the surfaces of each level. A view that waits for a program shows nothing, so a level changes only once the programs of both levels are ready.
class LodPrograms3D final {
  public:
    // Whether the programs of a level are ready, or some surface of it has none that leaves points out, so the level changes at once.
    enum class Readiness : std::uint8_t {
        Unknown,
        Ready,
        Refused,
    };

    // A level whose programs the renderer looks for in the frame.
    struct Asked {
        std::uint64_t key = 0;
        bool waits = false;
        bool refused = false;
    };

    // Forgets every answer, for a view that draws through other programs.
    void forget() noexcept;

    // Starts a frame and takes the answers of the frame before.
    void begin();

    [[nodiscard]] Readiness getReadiness(std::uint64_t key) const noexcept;

    // Asks for the programs of a level and returns its place among those asked in the frame, or none for a level that the frame asked for already.
    [[nodiscard]] std::optional<std::size_t> ask(std::uint64_t key);
    [[nodiscard]] std::span<Asked> getAsked() noexcept;

    // Tells that the renderer looked for the programs of every level that the frame asked for.
    void answer() noexcept;

    // What a change between two levels finds: it waits while one of them is unknown, and it is refused when one of them is.
    [[nodiscard]] static Readiness join(Readiness first, Readiness second) noexcept;

  private:
    // The answers that a view keeps at most, before it starts over.
    static constexpr std::size_t kMaxAnswers = 4096;

    std::unordered_map<std::uint64_t, Readiness> answers;
    std::unordered_map<std::uint64_t, std::size_t> places;
    std::vector<Asked> asked;
    bool answered = false;
};

} // namespace haylen::graphics3d
