import re
from pathlib import Path
from typing import ClassVar

from haylen.core.repository import Repository


class PhysicsVocabularyTest:
    """Every name of the Lua reference of 2D physics, its functions, methods, events, properties, options, keys and fields, is a name of the Lua reference of 3D physics once its dimension leaves it, such as `Body2D` and `Body3D`, so the two dimensions name one idea with one word, and only the ideas that 2D alone has keep words of their own, each listed here with the reason."""

    TWO_D = "docs/lua-api/physics2d.md"
    THREE_D = "docs/lua-api/physics3d.md"
    HEADING = re.compile(r"^(?P<level>#{2,5}) (?:\w+[.:])?(?P<name>[A-Za-z_]\w*)(?:\((?P<parameters>[^)]*)\))?")
    PARAMETER = re.compile(r"[A-Za-z_]\w*")
    NAME = re.compile(r"`'?([A-Za-z_]\w*)'?[`(]")
    DIMENSION = re.compile(r"(?:2D|3D|2d|3d)$")
    # The first cell of the header of a table whose rows each name a member of the API.
    NAMING_TABLES = frozenset({"Property", "Option", "Key", "Field", "Member", "Event", "Type", "Kind", "Method"})
    # The words of the flat shapes of 2D that name the solids of 3D.
    SHAPE_WORDS: ClassVar[dict[str, str]] = {"Circle": "Sphere", "Rect": "Box"}
    TWO_D_ONLY_TYPES: ClassVar[dict[str, str]] = {
        "Rope": "A rope of 2D hinges segments that a slack joint keeps from stretching and lays planks into a bridge, while the word chain names a collision shape in 2D.",
        "TopDownVehicle": "A car seen from above drives on the tires of its axles in a world without gravity, which only a game seen from above has.",
        "Terrain": "A terrain of 2D is a grid of samples that a game carves and fills, outlined into the static bodies of its chunks.",
        "Fluid": "A fluid of 2D is a crowd of particles that push each other apart, which 3D does not simulate.",
        "TileCollision": "A map of `haylen.tiled` is 2D by nature.",
    }
    TWO_D_ONLY: ClassVar[dict[str, frozenset[str]]] = {
        "The world of 2D scales world units to meters and steps Box2D with sub-steps, soft contacts and continuous sweeps, whose settings 3D does not have.": frozenset(
            {"pixelsPerMeter", "subSteps", "continuous", "contactHertz", "contactDampingRatio", "contactPushSpeed", "bullet", "continuousThreshold", "fastRotation"}
        ),
        "The statistics of 2D count the shapes, contacts and islands of Box2D and time the parts of its step.": frozenset(
            {"shapes", "contacts", "islands", "collideMilliseconds", "solveMilliseconds", "continuousMilliseconds", "sleepMilliseconds", "hookMilliseconds"}
        ),
        "Only a world of 2D wakes every body it holds in one call.": frozenset({"wakeAll"}),
        "The debug drawings of 2D draw into a canvas of the 2D renderer in a draw order, while 3D hands out its lines.": frozenset({"debugDraw", "debugDrawRays", "debugRays", "drawRay"}),
        "Picking at a point, rays that bounce, fans of rays, predicted paths and casts that a function filters hit by hit are queries of 2D games that 3D does not offer.": frozenset(
            {"pick", "bounceRay", "rayFan", "predictPath", "steps", "accept"}
        ),
        "The contacts of 2D read into flat lists of numbers in every step, the fast path of games with many bodies, and name the child of a compound that touches.": frozenset(
            {"readContactBegins", "readContactEnds", "readSensorBegins", "readSensorEnds", "firstData", "secondData", "normalX", "normalY", "firstShape", "secondShape"}
        ),
        "Segments, convex polygons and chains of edges that loop are flat shapes, which have no solid in 3D.": frozenset({"newSegment", "newPolygon", "newChain", "loop"}),
        "Box2D gives a surface its rolling resistance and the speed of a conveyor.": frozenset({"rollingResistance", "tangentSpeed"}),
        "A platform that bodies jump through from below belongs to games seen from the side.": frozenset({"oneWay", "dropThrough", "droppingThrough"}),
        "A body of 2D moves to another world, lists the bodies in its sensors and hands its outlines to the lights and drawings of 2D.": frozenset({"moveToWorld", "overlaps", "outlines"}),
        "A fracture of 2D splits a polygon at once where it was hit, while 3D breaks a body into pieces made ahead.": frozenset({"fracture", "splitPolygon", "impact", "minimumArea"}),
        "The joints of Box2D hold on soft springs, keep a rest length and an offset and report the separation and the push of their motors.": frozenset(
            {"spring", "restLength", "constraintSpring", "linearSeparation", "angularSeparation", "motorForce", "motorTorque", "linearOffset", "angularOffset"}
        ),
        "A character of 2D moves by a delta and clips its velocity against walls and ceilings, which games seen from the side need.": frozenset({"move", "clip", "onWall", "onCeiling"}),
        "The car of 2D seen from the side drives two wheel joints with motors sized from an acceleration and a top speed, while the cars of 3D model an engine, a gearbox and their tires.": frozenset(
            {
                "addVehicle",
                "chassisWidth",
                "chassisHeight",
                "wheelRadius",
                "rearWheel",
                "frontWheel",
                "wheelDensity",
                "wheelFriction",
                "suspensionTravel",
                "topSpeed",
                "brakeAcceleration",
                "airControl",
                "antiRoll",
            }
        ),
        "A grabber of 2D takes the body nearest to a point within a radius, while 3D grabs along a ray.": frozenset({"pickRadius"}),
        "The wind of 2D turns part of its push across the wind, so plates and leaves sail.": frozenset({"lift"}),
    }

    @staticmethod
    def names(path: Path, parameters: bool) -> dict[str, set[str]]:
        """Returns each name of the reference without its dimension, with the types of the sections that name it."""
        found: dict[str, set[str]] = {}
        section = ""
        table = None
        for line in path.read_text(encoding="utf-8").splitlines():
            heading = PhysicsVocabularyTest.HEADING.match(line)
            if heading:
                table = None
                if len(heading.group("level")) == 2:
                    section = PhysicsVocabularyTest.DIMENSION.sub("", heading.group("name"))
                if heading.group("parameters") is not None:
                    words = [heading.group("name")]
                    if parameters:
                        words += PhysicsVocabularyTest.PARAMETER.findall(heading.group("parameters"))
                    for word in words:
                        found.setdefault(PhysicsVocabularyTest.DIMENSION.sub("", word), set()).add(section)
                continue
            if not line.startswith("|"):
                table = None
                continue
            first = line.split("|")[1].strip()
            if first in PhysicsVocabularyTest.NAMING_TABLES:
                table = first
                continue
            if table is None or first.startswith("---"):
                continue
            for name in PhysicsVocabularyTest.NAME.findall(first):
                found.setdefault(PhysicsVocabularyTest.DIMENSION.sub("", name), set()).add(section)
        return found

    @staticmethod
    def in_three_d(name: str, three_d: dict[str, set[str]]) -> bool:
        for flat, solid in PhysicsVocabularyTest.SHAPE_WORDS.items():
            name = name.replace(flat, solid)
        return name in three_d

    @staticmethod
    def two_d_only() -> frozenset[str]:
        return frozenset().union(*PhysicsVocabularyTest.TWO_D_ONLY.values())

    @staticmethod
    def outside() -> list[str]:
        root = Repository.ROOT
        two_d = PhysicsVocabularyTest.names(root / PhysicsVocabularyTest.TWO_D, parameters=False)
        # The parameters of 3D count too, since 3D names some ideas only as the arguments of a function, such as the `children` of a compound.
        three_d = PhysicsVocabularyTest.names(root / PhysicsVocabularyTest.THREE_D, parameters=True)
        only = PhysicsVocabularyTest.two_d_only()
        outside = []
        for name, sections in two_d.items():
            if PhysicsVocabularyTest.in_three_d(name, three_d) or name in only or PhysicsVocabularyTest.TWO_D_ONLY_TYPES.keys() >= sections:
                continue
            outside.append(f"{name} of {', '.join(sorted(sections))}")
        return sorted(outside)

    def test_reads_the_names_of_both_references(self):
        root = Repository.ROOT
        two_d = PhysicsVocabularyTest.names(root / PhysicsVocabularyTest.TWO_D, parameters=False)
        three_d = PhysicsVocabularyTest.names(root / PhysicsVocabularyTest.THREE_D, parameters=True)
        assert {"newWorld", "addBody", "applyForce", "raycast", "contactBegin", "linearVelocity", "activeBodies"} <= two_d.keys()
        assert {"newWorld", "addBody", "applyForce", "raycast", "contactBegin", "linearVelocity", "activeBodies", "children"} <= three_d.keys()

    def test_every_word_of_2d_physics_is_a_word_of_3d_physics(self):
        outside = PhysicsVocabularyTest.outside()
        assert outside == [], (
            f"These names of the Lua reference of 2D physics name no idea of 3D physics: {outside}. Use the word of 3D for the same idea, or list an idea that 2D alone has with its reason."
        )

    def test_every_word_of_2d_alone_is_still_a_word_of_2d_and_none_of_3d(self):
        root = Repository.ROOT
        two_d = PhysicsVocabularyTest.names(root / PhysicsVocabularyTest.TWO_D, parameters=False)
        three_d = PhysicsVocabularyTest.names(root / PhysicsVocabularyTest.THREE_D, parameters=True)
        stale = sorted(name for name in PhysicsVocabularyTest.two_d_only() if name not in two_d or PhysicsVocabularyTest.in_three_d(name, three_d))
        assert stale == [], f"These words of 2D alone are no longer names of 2D only: {stale}. Take them out of the list."
        types = {section for sections in two_d.values() for section in sections}
        missing = sorted(PhysicsVocabularyTest.TWO_D_ONLY_TYPES.keys() - types)
        assert missing == [], f"These types of 2D alone have no section in the reference: {missing}."
