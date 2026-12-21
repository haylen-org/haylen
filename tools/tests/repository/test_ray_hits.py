import re
from pathlib import Path
from typing import ClassVar

from haylen.core.repository import Repository


class RayHitsTest:
    """Every type of the engine that a ray cast hands out, a `RayHit` or a `RaycastHit` of any context, holds the `math::RayHit2D` or `math::RayHit3D` of the ray in a field next to what it adds, such as the body or the entry it hit, so every hit of a dimension reads its point, normal and distance through the same fields, and the types that do not yet are listed here with the reason."""

    FOLDERS = ("engine/include", "engine/src", "engine/lua/include", "engine/lua/src")
    DECLARATION = re.compile(r"\b(?:struct|class) (?P<name>\w*(?:RayHit|RaycastHit)\w*)(?: final)?(?: : [^{;]+)? \{")
    MATH_HIT = re.compile(r"^\s*(?:haylen::)?(?:math::)?RayHit[23]D \w+(?:\{\})?;", re.MULTILINE)
    MATH = frozenset({"engine/include/haylen/math/RayHit2D.hpp:RayHit2D", "engine/include/haylen/math/RayHit3D.hpp:RayHit3D"})
    AWAITING_NAVIGATION: ClassVar[dict[str, str]] = {
        "engine/include/haylen/3d/navigation/NavMesh.hpp:RayHit": "The ray along the surface of a navigation mesh keeps its own fields until navigation gives its hits the fields of ray hits.",
        "engine/include/haylen/3d/navigation/NavVolume3D.hpp:RayHit": "The line through a navigation volume keeps its own fields until navigation gives its hits the fields of ray hits.",
    }

    @staticmethod
    def body(text: str, start: int) -> str:
        """Returns the text between the brace that opens at the index and the brace that closes it."""
        depth = 0
        for index in range(start, len(text)):
            if text[index] == "{":
                depth += 1
            elif text[index] == "}":
                depth -= 1
                if depth == 0:
                    return text[start + 1 : index]
        return text[start + 1 :]

    @staticmethod
    def hits() -> dict[str, bool]:
        """Returns every ray hit type of the engine by its file and name, with whether it holds a hit of `math`."""
        root = Repository.ROOT
        found: dict[str, bool] = {}
        for folder in RayHitsTest.FOLDERS:
            for path in sorted((root / folder).rglob("*.hpp")):
                text = path.read_text(encoding="utf-8")
                for declaration in RayHitsTest.DECLARATION.finditer(text):
                    key = f"{Path(path.relative_to(root)).as_posix()}:{declaration.group('name')}"
                    body = RayHitsTest.body(text, declaration.end() - 1)
                    found[key] = RayHitsTest.MATH_HIT.search(body) is not None
        return found

    def test_finds_the_hits_of_physics_and_of_the_spatial_structures(self):
        hits = RayHitsTest.hits()
        assert hits["engine/include/haylen/2d/physics/RaycastHit2D.hpp:RaycastHit2D"]
        assert hits["engine/include/haylen/3d/spatial/SpatialRayHit3D.hpp:SpatialRayHit3D"]
        assert hits.keys() >= RayHitsTest.MATH

    def test_every_ray_hit_holds_the_hit_of_math(self):
        hits = RayHitsTest.hits()
        apart = sorted(key for key, composed in hits.items() if not composed and key not in RayHitsTest.MATH and key not in RayHitsTest.AWAITING_NAVIGATION)
        assert apart == [], (
            f'These ray hits keep fields of their own instead of a hit of math: {apart}. Hold the hit of the ray in a field of type "math::RayHit2D" or "math::RayHit3D" and add only what the context knows, such as the body or the entry it hit.'
        )

    def test_every_hit_that_awaits_navigation_still_keeps_fields_of_its_own(self):
        hits = RayHitsTest.hits()
        stale = sorted(key for key in RayHitsTest.AWAITING_NAVIGATION if hits.get(key, True))
        assert stale == [], f"These ray hits no longer keep fields of their own or no longer exist: {stale}. Take them out of the list."
