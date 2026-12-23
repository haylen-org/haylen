#include "haylen/math/WaveSpectrum3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "haylen/math/Math.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::math {

// The constants of the JONSWAP spectrum give the peak and the scale of a sea that the wind had this much water to raise, and a sea with more water than the wind fills stops growing at the peak of a fully developed sea.
WaveSpectrum3D::WaveSpectrum3D(const Options& settings) : options(settings) {
    check(options);

    constexpr float kGravity = Math::kStandardGravity;
    const float speed = options.windSpeed;
    const float growing = 22.0F * Math::pow(kGravity * kGravity / (speed * options.fetch), 1.0F / 3.0F);
    peakFrequency = std::max(growing, 0.855F * kGravity / speed);
    scale = 0.076F * Math::pow(speed * speed / (options.fetch * kGravity), 0.22F) * kGravity * kGravity;

    const float natural = 4.0F * std::sqrt(sumEnergy(kFirstFrequency * 0.5F * peakFrequency, kHighestFrequency * peakFrequency));
    if (options.height) {
        const float ratio = *options.height / natural;
        scale *= ratio * ratio;
    }

    height = options.height.value_or(natural);
    detailHeight = 4.0F * std::sqrt(sumEnergy(kLastFrequency * peakFrequency, kHighestFrequency * peakFrequency));
    const float longest = kLastFrequency * peakFrequency;
    detailWavelength = Math::kTau * kGravity / (longest * longest);
    waves = GerstnerWaves3D(makeWaves());
}

void WaveSpectrum3D::check(const Options& settings) {
    const bool directed = std::isfinite(settings.direction.x) && std::isfinite(settings.direction.y) && settings.direction.getLength() > 0.0F;
    const bool blown = std::isfinite(settings.windSpeed) && settings.windSpeed > 0.0F && std::isfinite(settings.fetch) && settings.fetch > 0.0F;
    const bool shaped = settings.spread >= 0.0F && settings.spread <= 1.0F && settings.choppiness >= 0.0F && settings.choppiness <= 2.0F;
    const bool raised = !settings.height || (std::isfinite(*settings.height) && *settings.height > 0.0F);
    if (!directed || !blown || !shaped || !raised) {
        throw std::invalid_argument("The waves of a wind need a direction that is not zero, a wind speed, a fetch and a height above zero, a spread from 0 to 1 and a choppiness from 0 to 2.");
    }
}

float WaveSpectrum3D::getDensity(float frequency) const noexcept {
    const float ratio = peakFrequency / frequency;
    const float square = ratio * ratio;
    const float width = frequency <= peakFrequency ? 0.07F : 0.09F;
    const float away = (frequency / peakFrequency - 1.0F) / width;
    const float peak = Math::pow(3.3F, Math::exp(-0.5F * away * away));
    const float fifth = frequency * frequency * frequency * frequency * frequency;
    return scale / fifth * Math::exp(-1.25F * square * square) * peak;
}

// The steps grow with the frequency, as the waves of a spectrum do.
float WaveSpectrum3D::sumEnergy(float from, float to) const noexcept {
    const float growth = Math::pow(to / from, 1.0F / static_cast<float>(kSteps));
    float energy = 0.0F;
    float start = from;
    for (int step = 0; step < kSteps; ++step) {
        const float end = start * growth;
        energy += getDensity((start + end) * 0.5F) * (end - start);
        start = end;
    }

    return energy;
}

// Each wave holds the energy of its share of the frequencies, at a frequency of its own inside the share, so the waves never fall back in step.
std::vector<GerstnerWaves3D::Wave> WaveSpectrum3D::makeWaves() const {
    Random random(options.seed);
    const float along = Math::atan2(options.direction.y, options.direction.x);
    const float growth = Math::pow(kLastFrequency / kFirstFrequency, 1.0F / static_cast<float>(kWaves));
    std::vector<GerstnerWaves3D::Wave> made;
    made.reserve(kWaves);
    float start = kFirstFrequency * peakFrequency;
    for (std::size_t index = 0; index < kWaves; ++index) {
        const float end = start * growth;
        const float frequency = random.range(start, end);
        const float number = frequency * frequency / Math::kStandardGravity;
        const float amplitude = std::sqrt(2.0F * sumEnergy(start, end));

        // The waves that follow the wind spread around it by the square of the cosine of their angle.
        float turn = random.range(-Math::kPi, Math::kPi);
        if (!random.chance(options.spread)) {
            float share = 0.0F;
            do {
                turn = random.range(-0.5F * Math::kPi, 0.5F * Math::kPi);
                share = Math::cos(turn) * Math::cos(turn);
            } while (random.nextFloat() > share);
        }

        const float steepness = std::min(options.choppiness * number * amplitude * static_cast<float>(kWaves), 1.0F);
        made.push_back({.direction = {Math::cos(along + turn), Math::sin(along + turn)}, .wavelength = Math::kTau / number, .amplitude = amplitude, .steepness = steepness, .phase = random.range(0.0F, Math::kTau)});
        start = end;
    }

    return made;
}

} // namespace haylen::math
