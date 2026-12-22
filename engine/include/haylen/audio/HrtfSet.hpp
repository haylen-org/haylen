#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace haylen::audio {

// The head-related impulse responses that place a sound around a listener on headphones: for each measured direction, how the sound of that direction reaches the left and the right ear. Directions are an azimuth in radians, 0 ahead and growing to the right, and an elevation in radians, 0 on the horizon and growing up. The set keeps each response without the delay before its sound arrives and keeps that delay apart, so a direction between the measured ones takes the responses and the delays of its nearest directions weighted by how near they are, without the echoes that adding responses with different delays makes. `generate` computes a set from a model of a spherical head with the echoes of the outer ear and the shoulder, and a set measured on a person or a dummy head reaches the engine through the constructor.
class HrtfSet final {
  public:
    // One measured direction with the impulse response of each ear, both as long as each other, at the sample rate of the set.
    struct Response {
        float azimuth = 0.0F;
        float elevation = 0.0F;
        std::vector<float> left;
        std::vector<float> right;
    };

    // The delay in samples before the sound of one direction reaches each ear, which `interpolate` returns next to the responses it writes.
    struct Delays {
        float left = 0.0F;
        float right = 0.0F;
    };

    // The radius in meters of an average head, which the generated set models and which places the ears that hear a binaural voice nearby.
    static constexpr float kHeadRadius = 0.0875F;

    static constexpr std::uint32_t kMinSampleRate = 8000;
    static constexpr std::uint32_t kMaxSampleRate = 384000;
    static constexpr std::size_t kMaxLength = 2048;
    static constexpr std::size_t kMaxResponses = 16384;

    // Takes measured responses, which the set aligns and scales so that the direction ahead plays as loud as the sound itself. Throws `std::invalid_argument` for a sample rate out of range, no response, more than `kMaxResponses`, responses of different lengths, longer than `kMaxLength` or holding a value that is not finite, a direction that is not finite and a response that is silent.
    HrtfSet(std::uint32_t sampleRate, std::vector<Response> responses);

    // Reads a file of the `.hrtf` format, and throws `content::Error` that names the file by its name for bytes that break a rule of the format.
    [[nodiscard]] static HrtfSet decode(std::span<const std::byte> bytes, std::string_view name);

    // Computes the set of a spherical head of average size at the sample rate, every 10 degrees of azimuth and elevation from 40 degrees below the horizon to straight up.
    [[nodiscard]] static HrtfSet generate(std::uint32_t sampleRate);

    [[nodiscard]] std::uint32_t getSampleRate() const noexcept {
        return sampleRate;
    }
    [[nodiscard]] std::size_t getLength() const noexcept {
        return length;
    }
    [[nodiscard]] std::size_t getResponseCount() const noexcept {
        return directions.size();
    }

    // Returns the responses that made the set in the bytes of a file of the `.hrtf` format, which a mixer of the contract receives and which two sets of the same responses share.
    [[nodiscard]] std::span<const std::byte> getFile() const noexcept {
        return file;
    }

    // Writes the responses of the direction into spans of at least `getLength` values and returns the delay of each ear in samples. It allocates nothing.
    Delays interpolate(float azimuth, float elevation, std::span<float> left, std::span<float> right) const noexcept;

  private:
    // A direction as a unit vector, x to the right, y up and z ahead.
    struct Direction {
        float x = 0.0F;
        float y = 0.0F;
        float z = 1.0F;
    };

    // The samples before the sound arrives that a response keeps, so the ringing of a band-limited onset stays whole.
    static constexpr std::size_t kLead = 2;

    // How many measured directions a direction between them takes.
    static constexpr std::size_t kNearest = 3;

    // The angle in radians within which a direction is a measured one.
    static constexpr float kSameAngle = 1e-3F;

    [[nodiscard]] static Direction toDirection(float azimuth, float elevation) noexcept;
    [[nodiscard]] static std::size_t findOnset(std::span<const float> response) noexcept;
    void addResponse(const Response& response);
    std::size_t align(std::span<const float> response);

    std::uint32_t sampleRate;
    std::size_t length = 0;
    std::vector<Direction> directions;
    std::vector<Delays> delays;

    // The aligned responses of every direction, one after the other, the left ear of each before its right ear.
    std::vector<float> samples;
    std::vector<std::byte> file;
};

} // namespace haylen::audio
