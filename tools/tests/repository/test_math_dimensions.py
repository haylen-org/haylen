import re
from typing import ClassVar

from haylen.core.repository import Repository


class MathDimensionsTest:
    """Every type of `haylen::math` that belongs to one dimension carries it in its name, such as `Sphere3D` and `Rect2D`, and its Lua type takes the same name, such as `haylen.Sphere3D`, while the types without a dimension are listed here with the reason they have none."""

    TYPE = re.compile(r"^(?:struct|class) (\w+)(?= final| \{| :)", re.MULTILINE)
    LUA_TYPE = re.compile(r"Type<(?:const )?haylen::math::(\w+)>\s*\{\s*static constexpr const char\* kName = \"haylen\.(\w+)\"")
    WITHOUT_DIMENSION: ClassVar[dict[str, str]] = {
        "Vec2": "Vectors, matrices and quaternions carry their size in their name, as in shader languages.",
        "Vec3": "Vectors, matrices and quaternions carry their size in their name, as in shader languages.",
        "Vec4": "Vectors, matrices and quaternions carry their size in their name, as in shader languages.",
        "Mat3": "Vectors, matrices and quaternions carry their size in their name, as in shader languages.",
        "Mat4": "Vectors, matrices and quaternions carry their size in their name, as in shader languages.",
        "Quat": "Vectors, matrices and quaternions carry their size in their name, as in shader languages.",
        "DualQuat": "Vectors, matrices and quaternions carry their size in their name, as in shader languages.",
        "MatrixBatch": "It runs the matrices and vectors of any size in batches.",
        "Color": "A color has no dimension.",
        "ColorSpace": "A color has no dimension.",
        "Photometry": "The units of light have no dimension.",
        "Math": "Numbers have no dimension.",
        "Easing": "Numbers have no dimension.",
        "EasingCurve": "Numbers have no dimension.",
        "FloatRange": "Numbers have no dimension.",
        "Random": "Numbers have no dimension.",
        "ShuffleBag": "Numbers have no dimension.",
        "WeightedChoice": "Numbers have no dimension.",
        "Spring": "Numbers have no dimension.",
        "HampelFilter": "A filter of a signal over time has no dimension.",
        "KalmanFilter": "A filter of a signal over time has no dimension.",
        "LowPassFilter": "A filter of a signal over time has no dimension.",
        "MedianFilter": "A filter of a signal over time has no dimension.",
        "MovingAverage": "A filter of a signal over time has no dimension.",
        "SignalFilterHelper": "A filter of a signal over time has no dimension.",
        "Insets": "The edges of an area of the screen belong to the screen, as the UI and the safe area that take them do.",
        "MarchingSquares": "The name of the method says its dimension, as the squares it marches through are flat.",
        "Spherical": "The name of the coordinates says their dimension, as a sphere is 3D by nature.",
        "Cylindrical": "The name of the coordinates says their dimension, as a cylinder is 3D by nature.",
        "SphericalHarmonics": "The name says its dimension, as the directions it holds lie on a sphere.",
        "NurbsSurface": "The name says its dimension, as a surface of control points in space is 3D by nature.",
        "NurbsVolume": "The name says its dimension, as a volume is 3D by nature.",
    }

    @staticmethod
    def types(text: str) -> list[str]:
        return MathDimensionsTest.TYPE.findall(text)

    @staticmethod
    def without_dimension(names: list[str]) -> list[str]:
        return [name for name in names if not name.endswith(("2D", "3D")) and name not in MathDimensionsTest.WITHOUT_DIMENSION]

    def test_every_type_of_one_dimension_carries_it(self):
        root = Repository.ROOT
        names = [name for header in sorted((root / "engine/include/haylen/math").glob("*.hpp")) for name in MathDimensionsTest.types(header.read_text(encoding="utf-8"))]
        assert {"Sphere3D", "Rect2D", "Vec3"} <= set(names)
        missing = MathDimensionsTest.without_dimension(names)
        assert missing == [], f"These types of haylen::math belong to one dimension and lack it in their name: {missing}."
        listed = sorted(set(MathDimensionsTest.WITHOUT_DIMENSION) - set(names))
        assert listed == [], f"These types listed without a dimension no longer exist: {listed}."

    def test_every_lua_type_of_math_takes_the_name_of_its_type(self):
        root = Repository.ROOT
        headers = [root / "engine/lua/include/haylen/lua/TypeConverter.hpp", *sorted((root / "engine/lua/src/math").glob("*.hpp"))]
        pairs = [pair for header in headers for pair in MathDimensionsTest.LUA_TYPE.findall(header.read_text(encoding="utf-8"))]
        assert ("Sphere3D", "Sphere3D") in pairs
        differing = [f"haylen::math::{name} is haylen.{lua}" for name, lua in pairs if name != lua]
        assert differing == [], f"These Lua types of haylen.math take another name than their type: {differing}."

    def test_the_scan_finds_a_type_without_its_dimension(self):
        names = MathDimensionsTest.types("struct Sphere {\n};\nclass Frustum3D final {\n};\nstruct Vec2 {\n};\n")
        assert names == ["Sphere", "Frustum3D", "Vec2"]
        assert MathDimensionsTest.without_dimension(names) == ["Sphere"]
