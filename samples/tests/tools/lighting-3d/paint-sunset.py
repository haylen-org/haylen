"""Paints the panorama of a sunset of the sky test of 3D lighting: a low sun over two ranges of hills, a warm horizon under a violet zenith and long clouds that the sun lights from below, in linear light, so the disk of the sun stays many times as bright as the sky around it.

Run it from the repository with `uv run samples/tests/tools/lighting-3d/paint-sunset.py`. The middle column looks along negative z, and the sun stands to its right.
"""

from pathlib import Path

import numpy

from haylen_art.radiance_image import RadianceImage


class SunsetSky:
    """The light of the sky by the angles around the up axis and over the horizon, in degrees."""

    PATH = Path(__file__).resolve().parents[2] / "content" / "lighting-3d" / "sunset.hdr"
    WIDTH, HEIGHT = 1024, 512
    # The rays of each pixel along each side, which smooth the ridges of the hills and the disk of the sun.
    SAMPLES = 2
    SEED = 11

    # The test turns the light of its sun by the same two angles.
    SUN_TURN = 28.0
    SUN_HEIGHT = 8.0
    SUN_RADIUS = 1.1
    SUN_LIGHT = (170.0, 92.0, 36.0)

    # The light of the sky at heights over the horizon, blended between them.
    HEIGHTS = (0.0, 6.0, 16.0, 35.0, 90.0)
    LIGHTS = ((2.1, 0.92, 0.36), (1.75, 0.82, 0.42), (1.0, 0.6, 0.55), (0.42, 0.4, 0.6), (0.17, 0.22, 0.42))
    CLOUD_SHADE = (0.42, 0.3, 0.4)
    CLOUD_GLOW = (3.4, 1.5, 0.7)
    FAR_HILLS = (0.42, 0.24, 0.26)
    NEAR_HILLS = (0.12, 0.085, 0.105)
    GROUND = (0.34, 0.26, 0.21)

    @staticmethod
    def smooth(value: numpy.ndarray, start: float, end: float) -> numpy.ndarray:
        share = numpy.clip((value - start) / (end - start), 0, 1)
        return share * share * (3 - 2 * share)

    @staticmethod
    def noise(turn: numpy.ndarray, height: numpy.ndarray, random: numpy.random.Generator, stretch: float) -> numpy.ndarray:
        """A soft noise around 0 of waves that close around the horizon, long along it and `stretch` times as short across it."""
        total = numpy.zeros_like(turn)
        weight = 0.0
        for octave in range(5):
            count = 4 * 2**octave
            strength = 0.6**octave
            for _ in range(7):
                around = random.integers(-count, count + 1)
                over = random.uniform(-count, count) * stretch
                total += strength * numpy.sin(numpy.radians(turn * around + height * over) + random.uniform(0, 2 * numpy.pi))
            weight += strength * strength * 7 / 2
        return total / numpy.sqrt(weight)

    @staticmethod
    def ridge(turn: numpy.ndarray, random: numpy.random.Generator, waves: tuple[int, ...], rise: float) -> numpy.ndarray:
        """The height of a range of hills around the horizon."""
        total = numpy.zeros_like(turn)
        for wave in waves:
            total += numpy.sin(numpy.radians(turn * wave) + random.uniform(0, 2 * numpy.pi)) / numpy.sqrt(wave)
        return rise * (1 + 0.55 * total)

    @staticmethod
    def paint() -> numpy.ndarray:
        count = SunsetSky.SAMPLES
        random = numpy.random.default_rng(SunsetSky.SEED)
        columns = (numpy.arange(SunsetSky.WIDTH * count) + 0.5) / (SunsetSky.WIDTH * count) * 360 - 180
        rows = 90 - (numpy.arange(SunsetSky.HEIGHT * count) + 0.5) / (SunsetSky.HEIGHT * count) * 180
        turn, height = numpy.meshgrid(columns, rows)

        light = numpy.stack([numpy.interp(height, SunsetSky.HEIGHTS, channel) for channel in zip(*SunsetSky.LIGHTS, strict=True)], axis=2)
        level = numpy.radians(height)
        sun_level = numpy.radians(SunsetSky.SUN_HEIGHT)
        facing = numpy.sin(level) * numpy.sin(sun_level) + numpy.cos(level) * numpy.cos(sun_level) * numpy.cos(numpy.radians(turn - SunsetSky.SUN_TURN))
        away = numpy.degrees(numpy.arccos(numpy.clip(facing, -1, 1)))
        # The side of the sky away from the sun lies in the shade of the evening.
        light *= (0.45 + 0.55 * numpy.exp(-((away / 95) ** 2)))[..., None]
        glow = numpy.exp(-((away / 9) ** 2))[..., None] * (3.2, 1.6, 0.5) + numpy.exp(-((away / 28) ** 2))[..., None] * (0.9, 0.4, 0.12)
        light += glow

        cloud = SunsetSky.smooth(SunsetSky.noise(turn, height, random, 3.5), 0.35, 1.5)
        cloud *= SunsetSky.smooth(height, 3, 10) * (1 - SunsetSky.smooth(height, 38, 62))
        lit = numpy.exp(-((away / 45) ** 2)) * (1 - 0.6 * cloud)
        shine = numpy.array(SunsetSky.CLOUD_SHADE) * (1 - lit[..., None]) + numpy.array(SunsetSky.CLOUD_GLOW) * lit[..., None]
        light = light * (1 - 0.85 * cloud[..., None]) + shine * 0.85 * cloud[..., None]
        disk = 1 - SunsetSky.smooth(away, SunsetSky.SUN_RADIUS * 0.9, SunsetSky.SUN_RADIUS)
        light += disk[..., None] * SunsetSky.SUN_LIGHT

        # The haze in front of the hills glows toward the sun.
        haze = numpy.exp(-((away / 30) ** 2))[..., None]
        for waves, rise, paint in (((2, 5, 9, 17), 3.0, SunsetSky.FAR_HILLS), ((3, 7, 13, 23, 41), 1.3, SunsetSky.NEAR_HILLS)):
            top = SunsetSky.ridge(turn, random, waves, rise)
            light = numpy.where((height < top)[..., None], numpy.array(paint) * (1 + 1.6 * haze), light)
        ground = numpy.array(SunsetSky.GROUND) * (1 + 0.8 * haze) * (0.75 + 0.25 * SunsetSky.smooth(-height, 0, 40))[..., None]
        below = SunsetSky.smooth(-height, 0, 2.5)[..., None]
        light = light * (1 - below) + ground * below
        return light.reshape(SunsetSky.HEIGHT, count, SunsetSky.WIDTH, count, 3).mean(axis=(1, 3))

    @staticmethod
    def main() -> None:
        SunsetSky.PATH.parent.mkdir(parents=True, exist_ok=True)
        RadianceImage.write(SunsetSky.PATH, SunsetSky.paint())


if __name__ == "__main__":
    SunsetSky.main()
