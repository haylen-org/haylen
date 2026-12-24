#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

class Engine;

// The load of a scene, which its load hook receives. The load finishes once the hook returned and every deferral it took and every group it preloads finished, and it fails at its first failure. Its progress is the mean of the progress the scene reports and the progress of each group it preloads.
class SceneLoad final : public std::enable_shared_from_this<SceneLoad> {
  public:
    struct Progress {
        float value = 0.0F;
        std::string message{};
    };

    // Keeps the load open until it completes or fails. A deferral destroyed before either fails the load, so a load never waits for work that was dropped, unless a failure that explains the drop follows it, such as the error of a hook that throws while it holds the deferral.
    class Deferral final {
      public:
        Deferral() = default;
        ~Deferral();

        Deferral(const Deferral&) = delete;
        Deferral& operator=(const Deferral&) = delete;
        Deferral(Deferral&& other) noexcept;
        Deferral& operator=(Deferral&& other) noexcept;

        void complete();
        void fail(const core::AppError& failure);

      private:
        friend class SceneLoad;

        explicit Deferral(std::weak_ptr<SceneLoad> value) : load(std::move(value)) {}

        void drop();

        std::weak_ptr<SceneLoad> load;
    };

    // Receives the failure of a preload, or nothing once its group loaded.
    using PreloadCompletion = std::function<void(const std::optional<core::AppError>& failure)>;

    SceneLoad(Engine& owner, Variant value);

    SceneLoad(const SceneLoad&) = delete;
    SceneLoad& operator=(const SceneLoad&) = delete;

    [[nodiscard]] const Variant& getParameters() const noexcept {
        return parameters;
    }

    // Reports the progress of the work the scene does itself, from 0 to 1, with an optional message for a loading view.
    void setProgress(float value, std::string text = {});
    [[nodiscard]] Progress getProgress() const;

    [[nodiscard]] Deferral defer();

    // Loads an asset preload group through the asset manager and holds the load until the group finished. An asset of the group that fails fails the load. The end of the owner drops the completion.
    void preload(std::string_view group, PreloadCompletion completion = {}, core::Lifetime owner = {});

    [[nodiscard]] bool isFinished() const noexcept {
        return pending == 0 && !error && !cancelled;
    }
    [[nodiscard]] const std::optional<core::AppError>& getError() const noexcept {
        return error;
    }

    // Returns whether the load finished, failed or was cancelled, after which nothing changes it anymore.
    [[nodiscard]] bool isOver() const noexcept {
        return pending == 0 || error || cancelled;
    }

  private:
    friend class SceneManager;

    [[nodiscard]] static std::optional<core::AppError> describeFailures(std::string_view group, const std::vector<std::string>& failures);

    // Releases one hold on the load: the load hook itself, which the scene manager releases once it returned, or a deferral.
    void release();
    void fail(const core::AppError& failure);
    void drop();
    void cancel() noexcept;

    Engine& engine;
    Variant parameters;
    std::optional<float> ownProgress;
    std::string message;
    std::vector<float> groups;
    std::size_t pending = 1;
    std::optional<core::AppError> error;
    bool dropped = false;
    bool cancelled = false;
};

} // namespace haylen::core
