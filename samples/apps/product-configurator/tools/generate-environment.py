"""Paints the environment of the showroom as a panorama of high dynamic range: the room around the chair with its tall window, the softbox under the ceiling and the strip light, each many times as bright as the walls, so the metals of the chair mirror them.

Run it from the repository with `uv run samples/apps/product-configurator/tools/generate-environment.py`. The walls take the light of the three lamps at each point, and the whole panorama is scaled so a surface that faces up gets the light of a white sky of the radiance 1.
"""

from dataclasses import dataclass
from pathlib import Path

import numpy

from haylen_art.radiance_image import RadianceImage


class ShowroomEnvironment:
    """The panorama of the showroom, seen from the middle of the chair in meters, with the up axis y and the front of the chair toward positive z."""

    @dataclass(frozen=True)
    class Lamp:
        """A rectangle of light on a side of the room: the axis that its side faces, the place of the side on it, the two spans on the other axes in their order, its light and the width of its soft edge."""

        axis: int
        place: float
        spans: tuple[tuple[float, float], tuple[float, float]]
        light: tuple[float, float, float]
        edge: float

    PATH = Path(__file__).resolve().parents[1] / "content" / "environments" / "showroom.hdr"
    WIDTH, HEIGHT = 1024, 512
    # The rays of each pixel along each side, which smooth the edges of the lamps.
    SAMPLES = 3
    EYE = (0.0, 0.45, 0.0)
    ROOM = ((-4.0, 4.0), (0.0, 3.4), (-4.5, 4.5))
    # The share of the light that each side of the room gives back, by its axis and its end: plaster walls, a floor of pale clay and a white ceiling.
    PAINT = (((0.8, 0.77, 0.72), (0.8, 0.77, 0.72)), ((0.78, 0.69, 0.58), (0.86, 0.85, 0.83)), ((0.8, 0.77, 0.72), (0.6, 0.56, 0.51)))
    WINDOW = Lamp(0, -4.0, ((0.6, 2.9), (0.2, 3.2)), (13.0, 14.2, 15.2), 0.03)
    SOFTBOX = Lamp(1, 3.4, ((-1.3, 1.3), (-0.9, 1.5)), (11.0, 10.5, 9.7), 0.12)
    STRIP = Lamp(0, 4.0, ((0.4, 2.9), (-0.5, -0.1)), (13.0, 11.4, 9.2), 0.05)
    LAMPS = (WINDOW, SOFTBOX, STRIP)
    # The bars of the window, by the axis they stand on, the middle of each and half its width.
    BARS = ((2, 1.2, 0.035), (2, 2.2, 0.035), (1, 2.05, 0.03))
    BAR_LIGHT = 0.05
    # The points of a lamp along each side that light the walls, and the light that reaches every wall from the others.
    LAMP_POINTS = 6
    BOUNCE = 0.55
    LUMINANCE = (0.2126, 0.7152, 0.0722)

    @staticmethod
    def directions() -> numpy.ndarray:
        """The direction of each ray, whose middle column looks along negative z, with the rows from straight up to straight down."""
        count = ShowroomEnvironment.SAMPLES
        columns = (numpy.arange(ShowroomEnvironment.WIDTH * count) + 0.5) / (ShowroomEnvironment.WIDTH * count)
        rows = (numpy.arange(ShowroomEnvironment.HEIGHT * count) + 0.5) / (ShowroomEnvironment.HEIGHT * count)
        longitude, polar = numpy.meshgrid((columns - 0.5) * 2 * numpy.pi, rows * numpy.pi)
        return numpy.stack((numpy.sin(polar) * numpy.sin(longitude), numpy.cos(polar), -numpy.sin(polar) * numpy.cos(longitude)), axis=2)

    @staticmethod
    def cover(value: numpy.ndarray, span: tuple[float, float], edge: float) -> numpy.ndarray:
        """How much of a span covers each value, from 0 outside to 1 inside, over a soft edge."""
        inside = numpy.minimum(value - span[0], span[1] - value)
        share = numpy.clip(inside / edge, 0, 1)
        return share * share * (3 - 2 * share)

    @staticmethod
    def lamp_light(points: numpy.ndarray, normals: numpy.ndarray) -> numpy.ndarray:
        """The light that reaches each point of the walls from the three lamps, over pi, without shadows, since nothing but the chair stands in the room."""
        light = numpy.zeros_like(points)
        for lamp in ShowroomEnvironment.LAMPS:
            others = [axis for axis in range(3) if axis != lamp.axis]
            steps = (numpy.arange(ShowroomEnvironment.LAMP_POINTS) + 0.5) / ShowroomEnvironment.LAMP_POINTS
            first, second = lamp.spans
            area = (first[1] - first[0]) * (second[1] - second[0]) / ShowroomEnvironment.LAMP_POINTS**2
            for along in steps:
                for across in steps:
                    source = numpy.zeros(3)
                    source[lamp.axis] = lamp.place
                    source[others[0]] = first[0] + (first[1] - first[0]) * along
                    source[others[1]] = second[0] + (second[1] - second[0]) * across
                    toward = source - points
                    # The points of the lamp stand apart, so a wall beside them takes the light of the distance between two points at least.
                    squared = numpy.maximum((toward * toward).sum(axis=2), area)
                    length = numpy.sqrt(squared)
                    facing = numpy.clip((toward * normals).sum(axis=2) / length, 0, 1)
                    leaving = numpy.abs(toward[..., lamp.axis]) / length
                    light += (facing * leaving * area / (numpy.pi * squared))[..., None] * numpy.array(lamp.light)
        return light

    @staticmethod
    def paint() -> numpy.ndarray:
        directions = ShowroomEnvironment.directions()
        eye = numpy.array(ShowroomEnvironment.EYE)
        room = numpy.array(ShowroomEnvironment.ROOM)
        ends = numpy.where(directions > 0, room[:, 1], room[:, 0])
        with numpy.errstate(divide="ignore"):
            distances = (ends - eye) / directions
        side = distances.argmin(axis=2)
        points = eye + directions * distances.min(axis=2)[..., None]
        far = numpy.take_along_axis(directions, side[..., None], axis=2)[..., 0] > 0

        paint = numpy.array(ShowroomEnvironment.PAINT)[side, far.astype(int)]
        normals = numpy.eye(3)[side] * numpy.where(far, -1.0, 1.0)[..., None]
        light = paint * (ShowroomEnvironment.lamp_light(points, normals) + ShowroomEnvironment.BOUNCE)

        for lamp in ShowroomEnvironment.LAMPS:
            others = [axis for axis in range(3) if axis != lamp.axis]
            on_side = (side == lamp.axis) & (far == (lamp.place > ShowroomEnvironment.EYE[lamp.axis]))
            share = on_side * ShowroomEnvironment.cover(points[..., others[0]], lamp.spans[0], lamp.edge) * ShowroomEnvironment.cover(points[..., others[1]], lamp.spans[1], lamp.edge)
            shine = numpy.broadcast_to(numpy.array(lamp.light), points.shape)
            if lamp is ShowroomEnvironment.WINDOW:
                for axis, middle, half in ShowroomEnvironment.BARS:
                    bar = ShowroomEnvironment.cover(points[..., axis], (middle - half, middle + half), half / 2)
                    shine = shine * (1 - bar * (1 - ShowroomEnvironment.BAR_LIGHT))[..., None]
            light = light * (1 - share[..., None]) + shine * share[..., None]
        return ShowroomEnvironment.shrink(light)

    @staticmethod
    def shrink(light: numpy.ndarray) -> numpy.ndarray:
        """The mean of the rays of each pixel."""
        count = ShowroomEnvironment.SAMPLES
        return light.reshape(ShowroomEnvironment.HEIGHT, count, ShowroomEnvironment.WIDTH, count, 3).mean(axis=(1, 3))

    @staticmethod
    def light_toward(light: numpy.ndarray, facing: tuple[float, float, float]) -> numpy.ndarray:
        """The light of the panorama on a surface that faces a direction, as the radiance of a sky of one color that gives the same."""
        rows = (numpy.arange(ShowroomEnvironment.HEIGHT) + 0.5) / ShowroomEnvironment.HEIGHT * numpy.pi
        columns = ((numpy.arange(ShowroomEnvironment.WIDTH) + 0.5) / ShowroomEnvironment.WIDTH - 0.5) * 2 * numpy.pi
        longitude, polar = numpy.meshgrid(columns, rows)
        directions = numpy.stack((numpy.sin(polar) * numpy.sin(longitude), numpy.cos(polar), -numpy.sin(polar) * numpy.cos(longitude)), axis=2)
        solid = numpy.sin(polar) * (numpy.pi / ShowroomEnvironment.HEIGHT) * (2 * numpy.pi / ShowroomEnvironment.WIDTH)
        weights = numpy.clip(directions @ numpy.array(facing), 0, None) * solid / numpy.pi
        return (light * weights[..., None]).sum(axis=(0, 1))

    @staticmethod
    def main() -> None:
        light = ShowroomEnvironment.paint()
        above = ShowroomEnvironment.light_toward(light, (0.0, 1.0, 0.0)) @ numpy.array(ShowroomEnvironment.LUMINANCE)
        ShowroomEnvironment.PATH.parent.mkdir(parents=True, exist_ok=True)
        RadianceImage.write(ShowroomEnvironment.PATH, light / above)


if __name__ == "__main__":
    ShowroomEnvironment.main()
