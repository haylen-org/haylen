from collections import Counter

import pytest

from haylen_art.mesh_shape import MeshShape
from haylen_art.vector_math import VectorMath


class MeshShapeTest:
    """The shapes that the scripts of the samples build their models from hold no gap and show their outside."""

    @pytest.mark.parametrize(
        "mesh",
        [
            pytest.param(MeshShape.box((2, 1, 0.5)), id="box"),
            pytest.param(MeshShape.rounded_box((2, 1, 0.5), 0.1), id="rounded box"),
            pytest.param(MeshShape.prism(2, 1, 1.5), id="prism"),
            pytest.param(MeshShape.cylinder(0.5, 2, 12, top_radius=0.2), id="cylinder"),
            pytest.param(MeshShape.cone(0.5, 1, 12), id="cone"),
            pytest.param(MeshShape.sphere(0.5, 8, 12), id="sphere"),
            pytest.param(MeshShape.roll(MeshShape.place(MeshShape.cone(0.5, 1, 12), offset=(1, 2, 3), scale=(1, 3, 0.5), yaw=0.7), 0.4), id="placed and rolled"),
        ],
    )
    def test_closes_with_its_faces_outward(self, mesh: dict) -> None:
        points = [tuple(round(value, 6) + 0.0 for value in point) for point in mesh["positions"]]
        edges = Counter()
        for start in range(0, len(mesh["indices"]), 3):
            corners = mesh["indices"][start : start + 3]
            a, b, c = (mesh["positions"][index] for index in corners)
            facing = VectorMath.cross(tuple(y - x for x, y in zip(a, b, strict=True)), tuple(y - x for x, y in zip(a, c, strict=True)))
            assert all(VectorMath.dot(facing, mesh["normals"][index]) > 0 for index in corners)
            edges.update((points[corners[side]], points[corners[(side + 1) % 3]]) for side in range(3))

        assert all(count == 1 and edges[(end, start)] == 1 for (start, end), count in list(edges.items()))
