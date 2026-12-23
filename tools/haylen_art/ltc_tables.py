"""Fits the linearly transformed cosines of the reflection of GGX that the area lights of 3D views read, and writes them into `engine/data/ltc-ggx.bin`.

A linearly transformed cosine is the distribution of a cosine over the hemisphere, turned and stretched by a 3 by 3 matrix, whose integral over a polygon has a closed form. For each roughness and angle of the view, the fit finds the matrix whose distribution matches the reflection of GGX with the visibility of Smith, correlated by height, times the cosine of the light, as the mesh program of 3D shades a surface, by the method of Nelder and Mead from the fit of the neighbouring cell. The table has 64 roughnesses, from 0 to 1 as the materials of 3D give them, across, and 64 angles of the view down, by the square root of 1 minus the cosine of the angle, each cell with two rows of four half floats: the inverse of the matrix, as its entries at the first row and first column, the first row and last column, the last row and first column and the last row and last column, and then the share of the light that the reflection keeps, the share that the Fresnel reflection of a grazing view adds to it, the middle entry of the inverse and the share of the light of a sky that a sheen of the roughness sends toward the view. A transformed cosine keeps its distribution at any scale of its matrix, so each inverse is scaled to make the geometric mean of its largest and smallest entry along the diagonal 1, which keeps the entries of the smoothest surfaces, whose matrices stretch the most, within the precision of half floats. Every sample of the fit lies on a fixed grid, so the fit writes the same bytes each time. Run it with `uv run python -m haylen_art.ltc_tables` to write the table, and with `--check` to fit it again and fail when it differs from the table of the repository.
"""

import functools
import sys

import numpy

from haylen.core.repository import Repository


class LtcTables:
    """The fit of the table, cell by cell, from the roughest to the smoothest surface and from a view along the normal to a grazing one."""

    PATH = Repository.ENGINE / "data" / "ltc-ggx.bin"
    SIZE = 64
    # The samples of each distribution that measure the error of a fit and the integrals of a cell, on a grid of this side.
    SAMPLES = 32
    # The smallest alpha of GGX, which keeps the reflection of the smoothest surface finite, as the mesh program does.
    MIN_ALPHA = 0.002
    MIN_SCALE = 1e-7
    # The smallest roughness of a sheen and the smallest square of the sine of its half vector, as the mesh program shades it, and the lights along the cosine from the normal and around it that measure its share.
    MIN_SHEEN = 0.07
    MIN_SINE2 = 0.0078125
    SHEEN_COSINES = 256
    SHEEN_TURNS = 128
    # The simplex of the method of Nelder and Mead starts this far from its first guess, and stops when its errors lie this close or after this many steps.
    SIMPLEX = 0.05
    TOLERANCE = 1e-5
    STEPS = 100

    @staticmethod
    def grid() -> tuple:
        """Returns the two numbers from 0 to 1 of every sample, at the middles of the cells of the grid."""
        steps = (numpy.arange(LtcTables.SAMPLES) + 0.5) / LtcTables.SAMPLES
        first, second = numpy.meshgrid(steps, steps, indexing="ij")
        return first.ravel(), second.ravel()

    @staticmethod
    def lambda_smith(alpha: float, cosine: numpy.ndarray) -> numpy.ndarray:
        """Returns the masking of Smith for directions at the cosines from the normal."""
        cosine = numpy.clip(cosine, 1e-7, 1.0)
        tangent2 = (1.0 - cosine * cosine) / (cosine * cosine)
        return 0.5 * (-1.0 + numpy.sqrt(1.0 + alpha * alpha * tangent2))

    @staticmethod
    def reflect(view: numpy.ndarray, lights: numpy.ndarray, alpha: float) -> tuple:
        """Returns the reflection of GGX times the cosine of each light, without Fresnel, its density when GGX samples the light, and the cosine between the view and the half vector."""
        half = view + lights
        half /= numpy.linalg.norm(half, axis=1, keepdims=True)
        cos_half = half[:, 2]
        alpha2 = alpha * alpha
        spread = cos_half * cos_half * (alpha2 - 1.0) + 1.0
        distribution = alpha2 / (numpy.pi * spread * spread)
        visibility = 1.0 / (1.0 + LtcTables.lambda_smith(alpha, numpy.full(len(lights), view[2])) + LtcTables.lambda_smith(alpha, lights[:, 2]))
        view_half = numpy.maximum(half @ view, 1e-7)
        value = distribution * visibility / (4.0 * view[2])
        density = distribution * cos_half * 0.25 / view_half
        above = lights[:, 2] > 0.0
        return numpy.where(above, value, 0.0), numpy.where(above, density, 0.0), view_half

    @staticmethod
    def sample_reflection(view: numpy.ndarray, alpha: float) -> numpy.ndarray:
        """Returns the lights that GGX samples on the grid for the view, by its half vectors."""
        first, second = LtcTables.grid()
        angle = 2.0 * numpy.pi * first
        radius = alpha * numpy.sqrt(second / (1.0 - second))
        normals = numpy.stack([radius * numpy.cos(angle), radius * numpy.sin(angle), numpy.ones_like(radius)], axis=1)
        normals /= numpy.linalg.norm(normals, axis=1, keepdims=True)
        return -view + 2.0 * normals * (normals @ view)[:, None]

    @staticmethod
    def matrix(frame: numpy.ndarray, parameters: numpy.ndarray) -> numpy.ndarray:
        """Returns the matrix of the distribution of the parameters, its scales along x and y and its shear of z toward x, in the frame whose columns are its axes."""
        m11, m22, m13 = parameters
        local = numpy.array([[m11, 0.0, m13], [0.0, m22, 0.0], [0.0, 0.0, 1.0]])
        return frame @ local

    @staticmethod
    def evaluate(matrix: numpy.ndarray, inverse: numpy.ndarray, lights: numpy.ndarray, magnitude: float) -> numpy.ndarray:
        """Returns the distribution of the matrix at each light, scaled by the magnitude."""
        original = lights @ inverse.T
        original /= numpy.linalg.norm(original, axis=1, keepdims=True)
        stretched = numpy.linalg.norm(original @ matrix.T, axis=1)
        jacobian = abs(numpy.linalg.det(matrix)) / stretched**3
        return magnitude * numpy.maximum(original[:, 2], 0.0) / numpy.pi / jacobian

    @staticmethod
    def sample_distribution(matrix: numpy.ndarray) -> numpy.ndarray:
        """Returns the lights that the distribution of the matrix samples on the grid, as cosines turned by the matrix."""
        first, second = LtcTables.grid()
        polar = numpy.arccos(numpy.sqrt(first))
        angle = 2.0 * numpy.pi * second
        cosines = numpy.stack([numpy.sin(polar) * numpy.cos(angle), numpy.sin(polar) * numpy.sin(angle), numpy.cos(polar)], axis=1)
        lights = cosines @ matrix.T
        return lights / numpy.linalg.norm(lights, axis=1, keepdims=True)

    @staticmethod
    def averages(view: numpy.ndarray, alpha: float) -> tuple:
        """Returns the share of the light that the reflection keeps, the share that Fresnel adds at a grazing view and the average direction of the reflected light, kept in the plane of the view."""
        lights = LtcTables.sample_reflection(view, alpha)
        value, density, view_half = LtcTables.reflect(view, lights, alpha)
        weight = numpy.where(density > 0.0, value / numpy.maximum(density, 1e-30), 0.0)
        count = len(lights)
        norm = weight.sum() / count
        fresnel = (weight * (1.0 - view_half) ** 5).sum() / count
        direction = (lights * weight[:, None]).sum(axis=0)
        direction[1] = 0.0
        return norm, fresnel, direction / numpy.linalg.norm(direction)

    @staticmethod
    def error(view: numpy.ndarray, alpha: float, matrix: numpy.ndarray, magnitude: float) -> float:
        """Returns the error between the reflection and the distribution of the matrix, sampled from both, each sample weighted as the sum of both densities would draw it."""
        inverse = numpy.linalg.inv(matrix)
        total = 0.0
        for lights in (LtcTables.sample_distribution(matrix), LtcTables.sample_reflection(view, alpha)):
            value, density, _ = LtcTables.reflect(view, lights, alpha)
            fitted = LtcTables.evaluate(matrix, inverse, lights, magnitude)
            fitted_density = fitted / magnitude
            difference = numpy.abs(value - fitted) ** 3
            total += (difference / numpy.maximum(density + fitted_density, 1e-30)).sum()
        return total / (2 * LtcTables.SAMPLES * LtcTables.SAMPLES)

    @staticmethod
    def cost(view: numpy.ndarray, alpha: float, frame: numpy.ndarray, magnitude: float, isotropic: bool, parameters: numpy.ndarray) -> float:
        """Returns the error of the parameters once they take the values a fit may take."""
        return LtcTables.error(view, alpha, LtcTables.matrix(frame, LtcTables.settle(parameters, isotropic)), magnitude)

    @staticmethod
    def settle(parameters: numpy.ndarray, isotropic: bool) -> numpy.ndarray:
        """Returns the parameters that a fit may take: scales above 0, and one scale without shear for a view along the normal, whose reflection is round."""
        m11 = max(parameters[0], LtcTables.MIN_SCALE)
        if isotropic:
            return numpy.array([m11, m11, 0.0])
        return numpy.array([m11, max(parameters[1], LtcTables.MIN_SCALE), parameters[2]])

    @staticmethod
    def nelder_mead(cost, start: numpy.ndarray) -> numpy.ndarray:
        """Returns the point that the method of Nelder and Mead reaches from the start, with reflection 1, expansion 2, contraction and shrink by half."""
        points = [start.copy()]
        for axis in range(len(start)):
            point = start.copy()
            point[axis] += LtcTables.SIMPLEX
            points.append(point)
        values = [cost(point) for point in points]
        for _ in range(LtcTables.STEPS):
            order = numpy.argsort(values, kind="stable")
            points = [points[index] for index in order]
            values = [values[index] for index in order]
            if abs(values[-1] - values[0]) <= LtcTables.TOLERANCE * max(abs(values[0]), 1e-30):
                break
            center = numpy.mean(points[:-1], axis=0)
            reflected = center + (center - points[-1])
            reflected_value = cost(reflected)
            if values[0] <= reflected_value < values[-2]:
                points[-1], values[-1] = reflected, reflected_value
                continue
            if reflected_value < values[0]:
                expanded = center + 2.0 * (center - points[-1])
                expanded_value = cost(expanded)
                if expanded_value < reflected_value:
                    points[-1], values[-1] = expanded, expanded_value
                else:
                    points[-1], values[-1] = reflected, reflected_value
                continue
            contracted = center + 0.5 * (points[-1] - center)
            contracted_value = cost(contracted)
            if contracted_value < values[-1]:
                points[-1], values[-1] = contracted, contracted_value
                continue
            for index in range(1, len(points)):
                points[index] = points[0] + 0.5 * (points[index] - points[0])
                values[index] = cost(points[index])
        return points[int(numpy.argmin(values))]

    @staticmethod
    def view(angle_index: int) -> numpy.ndarray:
        """Returns the direction of the view of a row of the table, in the plane of x and z, by the square root of 1 minus its cosine."""
        share = angle_index / (LtcTables.SIZE - 1)
        cosine = max(1.0 - share * share, 1e-4)
        return numpy.array([numpy.sqrt(1.0 - cosine * cosine), 0.0, cosine])

    @staticmethod
    def alpha(roughness_index: int) -> float:
        """Returns the alpha of GGX of a column of the table, the square of its roughness."""
        roughness = roughness_index / (LtcTables.SIZE - 1)
        return max(roughness * roughness, LtcTables.MIN_ALPHA)

    @staticmethod
    def sheen(view: numpy.ndarray, roughness_index: int) -> float:
        """Returns the share of the light of a sky of one radiance that a sheen of the roughness of a column sends toward the view: the integral over the lights of the distribution of its fibers with the visibility that the mesh program gives it, times the cosine of the light, at most 1."""
        inverse = 1.0 / max(roughness_index / (LtcTables.SIZE - 1), LtcTables.MIN_SHEEN) ** 2
        cosines = (numpy.arange(LtcTables.SHEEN_COSINES) + 0.5) / LtcTables.SHEEN_COSINES
        turns = (numpy.arange(LtcTables.SHEEN_TURNS) + 0.5) / LtcTables.SHEEN_TURNS * numpy.pi
        cosine, turn = numpy.meshgrid(cosines, turns, indexing="ij")
        # The lights on both sides of the plane of the view reflect the same, so the lights of one side stand for all.
        along = numpy.sqrt(1.0 - cosine * cosine) * numpy.cos(turn)
        view_light = view[0] * along + view[2] * cosine
        cos_half = (view[2] + cosine) / numpy.sqrt(2.0 + 2.0 * view_light)
        sine2 = numpy.maximum(1.0 - cos_half * cos_half, LtcTables.MIN_SINE2)
        distribution = (2.0 + inverse) * sine2 ** (inverse * 0.5) / (2.0 * numpy.pi)
        reflected = distribution * cosine / (4.0 * (cosine + view[2] - cosine * view[2]))
        return min(float(reflected.mean()) * 2.0 * numpy.pi, 1.0)

    @staticmethod
    def decode(data: bytes) -> numpy.ndarray:
        """Returns the table that the bytes hold, as an array of the angles of the view, the roughnesses and eight numbers each."""
        return numpy.frombuffer(data, dtype="<f2").astype(numpy.float64).reshape(LtcTables.SIZE, LtcTables.SIZE, 8)

    @staticmethod
    def stored_matrix(cell: numpy.ndarray) -> numpy.ndarray:
        """Returns the matrix of the distribution of a cell of the table, the inverse of its inverse."""
        inverse = numpy.array([[cell[0], 0.0, cell[1]], [0.0, cell[6], 0.0], [cell[2], 0.0, cell[3]]])
        return numpy.linalg.inv(inverse)

    @staticmethod
    def fit() -> numpy.ndarray:
        """Returns the table as an array of the angles of the view, the roughnesses and eight numbers each."""
        size = LtcTables.SIZE
        table = numpy.zeros((size, size, 8))
        fits = numpy.zeros((size, size, 3))
        for angle_index in range(size):
            view = LtcTables.view(angle_index)
            for roughness_index in reversed(range(size)):
                alpha = LtcTables.alpha(roughness_index)
                norm, fresnel, direction = LtcTables.averages(view, alpha)
                isotropic = angle_index == 0
                # The frame of the distribution turns its z axis to the average direction of the reflected light, in the plane of the view.
                frame = numpy.eye(3) if isotropic else numpy.array([[direction[2], 0.0, direction[0]], [0.0, 1.0, 0.0], [-direction[0], 0.0, direction[2]]])

                # A cell starts from the fit of the rougher cell beside it, or of the same roughness at the angle before, and the roughest view along the normal from a plain cosine.
                if isotropic and roughness_index == size - 1:
                    start = numpy.array([1.0, 1.0, 0.0])
                elif isotropic:
                    start = fits[angle_index, roughness_index + 1]
                else:
                    start = fits[angle_index - 1, roughness_index]

                cost = functools.partial(LtcTables.cost, view, alpha, frame, norm, isotropic)
                found = LtcTables.settle(LtcTables.nelder_mead(cost, start), isotropic)
                fits[angle_index, roughness_index] = found
                inverse = numpy.linalg.inv(LtcTables.matrix(frame, found))
                diagonal = numpy.abs(numpy.diag(inverse))
                inverse /= numpy.sqrt(diagonal.max() * diagonal.min())
                table[angle_index, roughness_index] = [inverse[0, 0], inverse[0, 2], inverse[2, 0], inverse[2, 2], norm, fresnel, inverse[1, 1], LtcTables.sheen(view, roughness_index)]
        return table

    @staticmethod
    def encode(table: numpy.ndarray) -> bytes:
        """Returns the table as little-endian half floats, row by row of the angles of the view."""
        return table.astype("<f2").tobytes()

    @staticmethod
    def main() -> None:
        data = LtcTables.encode(LtcTables.fit())
        if sys.argv[1:] == ["--check"]:
            if not LtcTables.PATH.exists() or LtcTables.PATH.read_bytes() != data:
                print(f"The table `{LtcTables.PATH.relative_to(Repository.ROOT)}` differs from what `haylen_art.ltc_tables` fits, so run it again.")
                sys.exit(1)
            print("The table of linearly transformed cosines is the one the tool fits.")
            return
        LtcTables.PATH.parent.mkdir(parents=True, exist_ok=True)
        LtcTables.PATH.write_bytes(data)
        print(f"Wrote the table of linearly transformed cosines in `{LtcTables.PATH.relative_to(Repository.ROOT)}`.")


if __name__ == "__main__":
    LtcTables.main()
