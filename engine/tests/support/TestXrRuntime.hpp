#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/RuntimeProvider.hpp"
#include "haylen/xr/SessionProvider.hpp"
#include "haylen/xr/TrackingClient.hpp"

namespace haylen::test {

// A runtime of XR named `test` that a test drives: it grants the modes the test names, opens one session at a time that reports only the states the test makes it report, and counts the frames that the engine begins and ends. Each frame shows 0.0125 seconds after the one before, or later by the periods that a test makes it miss. Its two views stand 0.0625 meters apart, each moved along x by the count of frames that began, so a test tells which frame a view comes from, unless `walks` is `false`, and draw side by side into one image of 2048 by 1024 pixels with its depth, or into its two layers of 1024 by 1024 pixels with `layered`, which a test of a real GPU device names in `image`. It composes layers only once a test lets it, each into one image of its own, or six faces of one cube image, whose handle is `kLayerColor` plus the number of the layer. Its sources of input are those that a test lists in `inputs`, and it records the pulses that their motors run. Its models of controllers are those that a test lists in `models`, which it reports once the engine asks for them, keeping the extensions of glTF of the request in `modelExtensions`. It reads the actions of the app that a test lists in `actions` itself, as a runtime that binds actions does, and keeps the bindings of the actions that the request named. Its bounds are those that a test lists in `bounds` and reports with `Session::reportBounds`. It enables every feature that the request names, offers the three blend modes, hands out `kNativeSession` as its handle `test.session`, follows the anchors of the app only once a test lets it, publishing each 0.01 meters above where the app put it, as a runtime that learned more of the world, casts the hit tests of the app only once a test lets it with `findsSurfaces`, and publishes in every frame what the function `track` of a test publishes.
class TestXrRuntime final : public xr::RuntimeProvider {
  public:
    // How far each view stands from the head along x, a power of two, so a view that walks adds up without rounding and a camera that walks against it holds the view still to the bit.
    static constexpr float kEyeOffset = 0.03125F;
    static constexpr std::uint64_t kLayerColor = 0x7E57'1000;
    static constexpr std::uint64_t kNativeSession = 0x7E57'5E55;
    static constexpr std::array<xr::SessionClient::BlendMode, 3> kBlendModes{xr::SessionClient::BlendMode::Opaque, xr::SessionClient::BlendMode::Additive, xr::SessionClient::BlendMode::AlphaBlend};

    // The image that both views draw into, by its graphics API, the handles of its color and its depth and the format of its color, which the null device takes as they come.
    struct Image {
        gpu::Api api = gpu::Api::None;
        std::uint64_t color = 0x7E57'0001;
        std::uint64_t depth = 0x7E57'0002;
        xr::SessionClient::ColorFormat colorFormat = xr::SessionClient::ColorFormat::Rgba8Srgb;
    };

    // A source of input that the sessions list, with the profile of its controller.
    struct Input {
        xr::SessionClient::InputSource state;
        std::string profile;
    };

    // A model of a controller that the sessions report once the engine asks for models, with its file and its nodes that move, each by its name.
    struct Model {
        xr::SessionClient::Model state;
        std::vector<std::byte> data;
        std::vector<std::pair<std::string, xr::SessionClient::ModelNode>> nodes;
    };

    // A pulse that the motor of a source of input ran.
    struct Pulse {
        std::uint64_t input = 0;
        float strength = 0.0F;
        float seconds = 0.0F;
    };

    class Session final : public xr::SessionProvider {
      public:
        Session(TestXrRuntime& owner, core::ContractCallback callback, xr::TrackingClient published, std::vector<std::string> enabled) : runtime(owner), events(std::move(callback)), tracking(published), features(std::move(enabled)) {}

        [[nodiscard]] xr::SessionClient::State getState() noexcept override {
            return state;
        }

        [[nodiscard]] xr::SessionClient::Frame beginFrame() override {
            ++runtime.begins;
            for (const auto& [id, pose] : anchors) {
                const xr::SessionClient::Pose refined{.position = pose.position + math::Vec3{0.0F, 0.01F, 0.0F}, .orientation = pose.orientation};
                tracking.setAnchor({.id = id, .location = {.tracked = true, .pose = refined}});
            }

            if (runtime.track) {
                runtime.track(tracking);
            }

            return {.displayTime = static_cast<double>(runtime.begins + runtime.missed) * 0.0125, .shouldRender = state != xr::SessionClient::State::Running, .viewCount = 2};
        }

        [[nodiscard]] xr::SessionClient::View getView(std::uint32_t index) override {
            if (index > 1) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The test runtime has two views.");
            }

            const float eye = index == 0 ? -kEyeOffset : kEyeOffset;
            const xr::SessionClient::Pose pose{.position = math::Vec3{(runtime.walks ? static_cast<float>(runtime.begins) : 0.0F) + eye, 1.6F, 0.0F}, .orientation = runtime.headTurn};
            return {.pose = pose, .fov = {-0.8F, 0.8F, 0.8F, -0.8F}, .width = 1024, .height = 1024, .scale = scale};
        }

        // Both views draw into one image of the runtime with its depth, side by side or each into a layer of its own.
        [[nodiscard]] xr::SessionClient::Target getTarget(std::uint32_t index) override {
            if (index > 1) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The test runtime has two views.");
            }

            if (runtime.layered) {
                return {.kind = xr::SessionClient::TargetKind::Texture, .api = runtime.image.api, .color = runtime.image.color, .depth = runtime.image.depth, .colorFormat = runtime.image.colorFormat, .depthFormat = xr::SessionClient::DepthFormat::Depth32Float, .width = 1024, .height = 1024, .layer = index, .layers = 2, .viewport = {0.0F, 0.0F, 1024.0F, 1024.0F}};
            }

            const float left = index == 0 ? 0.0F : 1024.0F;
            return {.kind = xr::SessionClient::TargetKind::Texture, .api = runtime.image.api, .color = runtime.image.color, .depth = runtime.image.depth, .colorFormat = runtime.image.colorFormat, .depthFormat = xr::SessionClient::DepthFormat::Depth32Float, .width = 2048, .height = 1024, .layers = 1, .viewport = {left, 0.0F, 1024.0F, 1024.0F}};
        }

        [[nodiscard]] xr::SessionClient::Location locate(xr::SessionClient::Space target, xr::SessionClient::Space) override {
            if (target == xr::SessionClient::Space::Unbounded) {
                throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The test runtime has no unbounded space.");
            }

            if (!runtime.knowsRoom) {
                return {.tracked = false, .pose = {.position = math::Vec3{100.0F, 0.0F, 0.0F}, .orientation = math::Quat::identity()}};
            }

            return {.tracked = true, .pose = {.position = math::Vec3{0.0F, 1.6F, 0.0F}, .orientation = math::Quat::identity()}};
        }

        void endFrame() override {
            ++runtime.ends;
        }

        [[nodiscard]] std::uint32_t getBoundsCount() noexcept override {
            readBounds = runtime.bounds;
            return static_cast<std::uint32_t>(readBounds.size());
        }

        [[nodiscard]] math::Vec2 getBoundsPoint(std::uint32_t index) override {
            if (index >= readBounds.size()) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The bounds of the test runtime have no such point.");
            }

            return readBounds[index];
        }

        [[nodiscard]] std::uint32_t getFrameRateCount() noexcept override {
            return 2;
        }

        [[nodiscard]] float getOfferedFrameRate(std::uint32_t index) override {
            if (index > 1) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The test runtime offers two frame rates.");
            }

            return index == 0 ? 72.0F : 90.0F;
        }

        [[nodiscard]] float getFrameRate() noexcept override {
            return rate;
        }

        void requestFrameRate(float value) override {
            if (value != 72.0F && value != 90.0F) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The test runtime offers 72 and 90 frames a second.");
            }

            rate = value;
        }

        // The views take the scale from the next frame on.
        void requestViewScale(float value) override {
            if (!(value > 0.0F && value <= 1.0F)) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The scale of the views of the test runtime is above 0 and at most 1.");
            }

            scale = value;
        }

        [[nodiscard]] float getFoveation() noexcept override {
            return foveation;
        }

        void setFoveation(float level) override {
            if (!(level >= 0.0F && level <= 1.0F)) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The foveation of the test runtime is from 0 to 1.");
            }

            foveation = level;
        }

        void setDepthRange(float nearPlane, float farPlane) noexcept override {
            runtime.depthRange = {nearPlane, farPlane};
        }

        void requestModels(std::span<const HaylenString> extensions) override {
            runtime.modelExtensions = read(extensions);
        }

        [[nodiscard]] std::uint32_t getModelCount() noexcept override {
            return runtime.modelExtensions ? static_cast<std::uint32_t>(runtime.models.size()) : 0;
        }

        [[nodiscard]] xr::SessionClient::Model getModel(std::uint32_t index) override {
            if (index >= getModelCount()) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The test runtime has no such model.");
            }

            return runtime.models[index].state;
        }

        [[nodiscard]] std::span<const std::byte> getModelData(std::uint64_t model) override {
            return findModel(model).data;
        }

        [[nodiscard]] std::uint32_t getActionCount() noexcept override {
            return static_cast<std::uint32_t>(runtime.actions.size());
        }

        [[nodiscard]] std::string_view getActionName(std::uint32_t index) override {
            return findAction(index).first;
        }

        [[nodiscard]] xr::SessionClient::ActionState getActionState(std::uint32_t index) override {
            return findAction(index).second;
        }

        [[nodiscard]] std::string_view getModelNodeName(std::uint64_t model, std::uint32_t node) override {
            return findModelNode(model, node).first;
        }

        [[nodiscard]] xr::SessionClient::ModelNode getModelNode(std::uint64_t model, std::uint32_t node) override {
            return findModelNode(model, node).second;
        }

        [[nodiscard]] std::uint64_t addLayer(const xr::SessionClient::LayerShape& shape) override {
            if (!runtime.composesLayers) {
                throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The test runtime composes no layers.");
            }

            ++runtime.layerCount;
            layers.emplace_back(runtime.layerCount, shape);
            return runtime.layerCount;
        }

        void updateLayer(std::uint64_t layer, const xr::SessionClient::LayerShape& shape) override {
            findLayer(layer) = shape;
        }

        [[nodiscard]] xr::SessionClient::Target getLayerTarget(std::uint64_t layer, std::uint32_t face) override {
            const xr::SessionClient::LayerShape& shape = findLayer(layer);
            const bool cube = shape.kind == xr::SessionClient::LayerKind::Cube;
            const auto width = static_cast<std::int32_t>(shape.pixelWidth);
            const auto height = static_cast<std::int32_t>(shape.pixelHeight);
            const auto kind = cube ? xr::SessionClient::TargetKind::Cube : xr::SessionClient::TargetKind::Texture;
            return {.kind = kind, .color = kLayerColor + layer, .colorFormat = xr::SessionClient::ColorFormat::Rgba8Srgb, .width = width, .height = height, .layer = face, .layers = cube ? 6U : 1U, .viewport = {0.0F, 0.0F, static_cast<float>(width), static_cast<float>(height)}};
        }

        void removeLayer(std::uint64_t layer) override {
            static_cast<void>(findLayer(layer));
            std::erase_if(layers, [layer](const auto& entry) { return entry.first == layer; });
        }

        [[nodiscard]] std::uint32_t getInputCount() noexcept override {
            return static_cast<std::uint32_t>(runtime.inputs.size());
        }

        [[nodiscard]] xr::SessionClient::InputSource getInputSource(std::uint32_t index) override {
            return findInput(index).state;
        }

        [[nodiscard]] std::string_view getInputProfile(std::uint32_t index) override {
            return findInput(index).profile;
        }

        void pulse(std::uint64_t input, float strength, float seconds) override {
            if (std::ranges::none_of(runtime.inputs, [input](const Input& entry) { return entry.state.id == input; })) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The test runtime has no such source of input.");
            }

            runtime.pulses.push_back({.input = input, .strength = strength, .seconds = seconds});
        }

        [[nodiscard]] std::uint32_t getFeatureCount() noexcept override {
            return static_cast<std::uint32_t>(features.size());
        }

        [[nodiscard]] std::string_view getFeature(std::uint32_t index) override {
            if (index >= features.size()) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The test runtime has no such feature.");
            }

            return features[index];
        }

        [[nodiscard]] std::uint32_t getBlendModeCount() noexcept override {
            return static_cast<std::uint32_t>(kBlendModes.size());
        }

        [[nodiscard]] xr::SessionClient::BlendMode getOfferedBlendMode(std::uint32_t index) override {
            if (index >= kBlendModes.size()) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The test runtime offers three blend modes.");
            }

            return kBlendModes[index];
        }

        [[nodiscard]] xr::SessionClient::BlendMode getBlendMode() noexcept override {
            return blendMode;
        }

        void setBlendMode(xr::SessionClient::BlendMode mode) override {
            blendMode = mode;
        }

        [[nodiscard]] std::uint64_t addAnchor(const xr::SessionClient::Pose& pose) override {
            if (!runtime.tracksAnchors) {
                throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The test runtime tracks no anchors.");
            }

            ++runtime.anchorCount;
            anchors.emplace_back(runtime.anchorCount, pose);
            return runtime.anchorCount;
        }

        void removeAnchor(std::uint64_t anchor) override {
            if (std::erase_if(anchors, [anchor](const auto& entry) { return entry.first == anchor; }) == 0) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The test runtime has no such anchor.");
            }
        }

        [[nodiscard]] std::uint64_t addHitTest(const xr::SessionClient::HitTest& test) override {
            if (!runtime.findsSurfaces) {
                throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The test runtime finds no surfaces.");
            }

            ++runtime.hitTestCount;
            hitTests.emplace_back(runtime.hitTestCount, test);
            return runtime.hitTestCount;
        }

        void removeHitTest(std::uint64_t test) override {
            if (std::erase_if(hitTests, [test](const auto& entry) { return entry.first == test; }) == 0) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The test runtime has no such hit test.");
            }
        }

        [[nodiscard]] std::uint64_t getNative(std::string_view name) override {
            if (name != "test.session") {
                throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The test runtime has only the handle \"test.session\".");
            }

            return kNativeSession;
        }

        // The anchors of the app that the session follows, by their numbers.
        [[nodiscard]] const std::vector<std::pair<std::uint64_t, xr::SessionClient::Pose>>& getAnchors() const noexcept {
            return anchors;
        }

        // The hit tests that the session casts, by their numbers.
        [[nodiscard]] const std::vector<std::pair<std::uint64_t, xr::SessionClient::HitTest>>& getHitTests() const noexcept {
            return hitTests;
        }

        // The layers that the session composes, by their numbers.
        [[nodiscard]] const std::vector<std::pair<std::uint64_t, xr::SessionClient::LayerShape>>& getLayers() const noexcept {
            return layers;
        }

        void close() noexcept override {
            runtime.closed = true;
        }

        void release() noexcept override {
            ++runtime.released;
            runtime.session.reset();
        }

        // Reports the state, or why the session ended with a kind other than `stateChanged`.
        void report(xr::SessionClient::State value, xr::SessionClient::EventKind kind = xr::SessionClient::EventKind::StateChanged, std::string_view message = {}) {
            state = kind == xr::SessionClient::EventKind::StateChanged ? value : xr::SessionClient::State::Ended;
            const xr::SessionClient::Event event{.kind = kind, .state = state, .message = message};
            events.invoke(xr::SessionClient::Event::toC(event).header);
        }

        // Reports that the bounds of the runtime changed, which keeps the state.
        void reportBounds() {
            const xr::SessionClient::Event event{.kind = xr::SessionClient::EventKind::BoundsChanged, .state = state};
            events.invoke(xr::SessionClient::Event::toC(event).header);
        }

      private:
        [[nodiscard]] const std::pair<std::string, xr::SessionClient::ActionState>& findAction(std::uint32_t index) const {
            if (index >= runtime.actions.size()) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The test runtime reads no such action.");
            }

            return runtime.actions[index];
        }

        [[nodiscard]] const Model& findModel(std::uint64_t model) const {
            const auto found = std::ranges::find_if(runtime.models, [model](const Model& entry) { return entry.state.id == model; });
            if (!runtime.modelExtensions || found == runtime.models.end()) {
                throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The test runtime has no such model.");
            }

            return *found;
        }

        [[nodiscard]] const std::pair<std::string, xr::SessionClient::ModelNode>& findModelNode(std::uint64_t model, std::uint32_t node) const {
            const Model& found = findModel(model);
            if (node >= found.nodes.size()) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The test model has no such node.");
            }

            return found.nodes[node];
        }

        [[nodiscard]] const Input& findInput(std::uint32_t index) const {
            if (index >= runtime.inputs.size()) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The test runtime has no such source of input.");
            }

            return runtime.inputs[index];
        }

        [[nodiscard]] xr::SessionClient::LayerShape& findLayer(std::uint64_t layer) {
            const auto found = std::ranges::find_if(layers, [layer](const auto& entry) { return entry.first == layer; });
            if (found == layers.end()) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The test runtime has no such layer.");
            }

            return found->second;
        }

        TestXrRuntime& runtime;
        core::ContractCallback events;
        xr::TrackingClient tracking;
        std::vector<std::string> features;
        std::vector<std::pair<std::uint64_t, xr::SessionClient::LayerShape>> layers;
        std::vector<std::pair<std::uint64_t, xr::SessionClient::Pose>> anchors;
        std::vector<std::pair<std::uint64_t, xr::SessionClient::HitTest>> hitTests;
        xr::SessionClient::BlendMode blendMode = xr::SessionClient::BlendMode::Opaque;
        std::vector<math::Vec2> readBounds;
        xr::SessionClient::State state = xr::SessionClient::State::Idle;
        float rate = 72.0F;
        float scale = 1.0F;
        float foveation = 0.0F;
    };

    // A binding of an action of the app that a request named.
    struct ActionBinding {
        std::string action;
        xr::RuntimeClient::ActionType type = xr::RuntimeClient::ActionType::Button;
        xr::SessionClient::Handedness handedness = xr::SessionClient::Handedness::None;
        std::string control;
    };

    // The session that the app asked for last.
    struct Request {
        xr::RuntimeClient::Mode mode = xr::RuntimeClient::Mode::Inline;
        xr::SessionClient::Space space = xr::SessionClient::Space::Viewer;
        std::vector<std::string> required;
        std::vector<std::string> optional;
        std::vector<ActionBinding> actions;
    };

    [[nodiscard]] std::string_view getName() noexcept override {
        return "test";
    }

    void getSupport(xr::RuntimeClient::Mode mode, HaylenCallback done) override {
        core::ContractCallback answer(done);
        if (holdsSupport) {
            heldSupport.push_back(std::move(answer));
            return;
        }

        xr::RuntimeClient::Support support{.state = xr::RuntimeClient::SupportState::Unsupported, .reason = "The test runtime does not run this mode."};
        if (granted.contains(mode)) {
            support = {.state = xr::RuntimeClient::SupportState::Granted};
        } else if (deniedModes.contains(mode)) {
            support = {.state = xr::RuntimeClient::SupportState::Denied, .reason = "The person turned XR off for the app."};
        }

        answer.invoke(xr::RuntimeClient::Support::toC(support).header);
    }

    [[nodiscard]] xr::SessionClient open(const xr::RuntimeClient::Request& value, HaylenCallback callback, xr::TrackingClient tracking) override {
        core::ContractCallback holder(callback);
        request = Request{.mode = value.mode, .space = value.space, .required = read(value.required), .optional = read(value.optional), .actions = {}};
        for (const HaylenXrRuntimeActionBinding& binding : value.actions) {
            const xr::RuntimeClient::ActionBinding named = xr::RuntimeClient::ActionBinding::fromC(binding);
            request->actions.push_back({.action = std::string(named.action), .type = named.type, .handedness = named.handedness, .control = std::string(named.control)});
        }

        if (failure) {
            throw core::ContractError(HAYLEN_RESULT_FAILED, *failure);
        }

        std::vector<std::string> enabled = request->required;
        enabled.insert(enabled.end(), request->optional.begin(), request->optional.end());
        session = std::make_unique<Session>(*this, std::move(holder), tracking, std::move(enabled));
        return session->getClient();
    }

    void grant(xr::RuntimeClient::Mode mode) {
        granted.insert(mode);
    }

    void deny(xr::RuntimeClient::Mode mode) {
        deniedModes.insert(mode);
    }

    // Answers every question for a mode that the runtime held with a grant.
    void grantHeldSupport() {
        const std::vector<core::ContractCallback> held = std::exchange(heldSupport, {});
        for (const core::ContractCallback& answer : held) {
            answer.invoke(xr::RuntimeClient::Support::toC({.state = xr::RuntimeClient::SupportState::Granted}).header);
        }
    }

    // Makes every later `open` fail with the sentence.
    void failOpening(std::string message) {
        failure = std::move(message);
    }

    [[nodiscard]] Session* getSession() const noexcept {
        return session.get();
    }

    std::optional<Request> request;
    int begins = 0;
    int ends = 0;
    int released = 0;
    int missed = 0;

    // Keeps the questions for a mode without an answer until the test grants them.
    bool holdsSupport = false;
    std::uint64_t layerCount = 0;
    bool closed = false;
    Image image;

    // The near and far planes of the depth of the views that the engine drew last.
    std::optional<math::Vec2> depthRange;

    // The sources of input of the sessions in every frame, and the pulses of their motors.
    std::vector<Input> inputs;
    std::vector<Pulse> pulses;

    // The actions of the app that the sessions read themselves, by their names, with their states in every frame.
    std::vector<std::pair<std::string, xr::SessionClient::ActionState>> actions;

    // The models of the controllers of the sessions, which they report once the engine asks for them with the extensions of glTF it reads.
    std::vector<Model> models;
    std::optional<std::vector<std::string>> modelExtensions;

    // The bounds of the area that the person walks in, on the floor of the space `stage`, which a session reads once it reports them.
    std::vector<math::Vec2> bounds;

    // Whether the sessions know where their spaces are, and otherwise they locate every space untracked, far from where it is.
    bool knowsRoom = true;

    // Whether the views move with every frame, and otherwise they stay where they are.
    bool walks = true;

    // How the head of the person is turned in every view.
    math::Quat headTurn = math::Quat::identity();

    // Whether the views draw into the two layers of the image, as a runtime with an array swapchain hands them out.
    bool layered = false;

    // Whether the sessions compose their layers, and otherwise they answer `unsupported` and the 3D renderer draws the layers.
    bool composesLayers = false;

    // Whether the sessions follow the anchors of the app, and otherwise they answer `unsupported` and the engine keeps the anchors.
    bool tracksAnchors = false;
    std::uint64_t anchorCount = 0;

    // Whether the sessions cast the hit tests of the app, whose hits `track` publishes, and otherwise they answer `unsupported`.
    bool findsSurfaces = false;
    std::uint64_t hitTestCount = 0;

    // What the sessions publish in every frame besides the anchors of the app.
    std::function<void(const xr::TrackingClient& tracking)> track;

  private:
    [[nodiscard]] static std::vector<std::string> read(std::span<const HaylenString> values) {
        std::vector<std::string> texts;
        for (const HaylenString value : values) {
            texts.emplace_back(core::ContractValues::fromC(value));
        }

        return texts;
    }

    std::set<xr::RuntimeClient::Mode> granted;
    std::set<xr::RuntimeClient::Mode> deniedModes;
    std::vector<core::ContractCallback> heldSupport;
    std::optional<std::string> failure;
    std::unique_ptr<Session> session;
};

} // namespace haylen::test
