#include "3d/graphics/LodPrograms3D.hpp"

namespace haylen::graphics3d {

void LodPrograms3D::forget() noexcept {
    answers.clear();
}

void LodPrograms3D::begin() {
    if (answers.size() > kMaxAnswers) {
        answers.clear();
    }

    for (const Asked& level : asked) {
        if (answered && !level.waits) {
            answers.insert_or_assign(level.key, level.refused ? Readiness::Refused : Readiness::Ready);
        }
    }

    asked.clear();
    places.clear();
    answered = false;
}

LodPrograms3D::Readiness LodPrograms3D::getReadiness(std::uint64_t key) const noexcept {
    const auto found = answers.find(key);
    return found != answers.end() ? found->second : Readiness::Unknown;
}

std::optional<std::size_t> LodPrograms3D::ask(std::uint64_t key) {
    if (!places.try_emplace(key, asked.size()).second) {
        return std::nullopt;
    }

    asked.push_back({.key = key});
    return asked.size() - 1;
}

std::span<LodPrograms3D::Asked> LodPrograms3D::getAsked() noexcept {
    return asked;
}

void LodPrograms3D::answer() noexcept {
    answered = true;
}

LodPrograms3D::Readiness LodPrograms3D::join(Readiness first, Readiness second) noexcept {
    if (first == Readiness::Unknown || second == Readiness::Unknown) {
        return Readiness::Unknown;
    }

    return first == Readiness::Refused ? first : second;
}

} // namespace haylen::graphics3d
