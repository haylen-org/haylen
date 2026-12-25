from collections.abc import Mapping
from dataclasses import dataclass
from typing import ClassVar

import pytest

from haylen.core.repository import Repository
from tests.support.lua_reference_names import LuaReferenceNames


class DimensionVocabularyTest:
    """The Lua references of 2D and of 3D name one idea with one word, such as `Body2D` and `Body3D` or `queryCircle` and `querySphere`, so whoever knows one dimension knows the other. Every name of a reference, its types, functions, methods, parameters, events, properties, options, keys and fields, is a name of the other one once its dimension leaves it, and the ideas that one dimension alone has are listed here with the reason."""

    @dataclass(frozen=True, kw_only=True)
    class Pair:
        """The two references of one context, with the pairs of a flat word of 2D and the solid word of 3D for the same idea, and what one dimension alone names by its reason. With `both_ways` the names of 3D are compared too, and so are the parameters of the functions. Physics compares only what 2D names, since its 3D has many ideas of its own."""

        context: str
        both_ways: bool
        flat_words: tuple[tuple[str, str], ...]
        two_d_only_types: Mapping[str, str]
        two_d_only: Mapping[str, frozenset[str]]
        three_d_only_types: Mapping[str, str]
        three_d_only: Mapping[str, frozenset[str]]

    PAIRS: ClassVar[tuple[Pair, ...]] = (
        Pair(
            context="physics",
            both_ways=False,
            flat_words=(("Circle", "Sphere"), ("Rect", "Box")),
            two_d_only_types={
                "Rope": "A rope of 2D hinges segments that a slack joint keeps from stretching and lays planks into a bridge, while the word chain names a collision shape in 2D.",
                "TopDownVehicle": "A car seen from above drives on the tires of its axles in a world without gravity, which only a game seen from above has.",
                "Terrain": "A terrain of 2D is a grid of samples that a game carves and fills, outlined into the static bodies of its chunks.",
                "Fluid": "A fluid of 2D is a crowd of particles that push each other apart, which 3D does not simulate.",
                "TileCollision": "A map of `haylen.tiled` is 2D by nature.",
            },
            two_d_only={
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
                    {"readContactBegins", "readContactPersists", "readContactEnds", "readSensorBegins", "readSensorEnds", "firstData", "secondData", "normalX", "normalY", "firstShape", "secondShape"}
                ),
                "Segments, convex polygons and chains of edges that loop are flat shapes, which have no solid in 3D.": frozenset({"newSegment", "newPolygon", "newChain", "loop"}),
                "Box2D gives a surface its rolling resistance and the speed of a conveyor.": frozenset({"rollingResistance", "tangentSpeed"}),
                "A platform that bodies jump through from below belongs to games seen from the side.": frozenset({"oneWay", "dropThrough", "droppingThrough", "oneWayPlatforms"}),
                "A body of 2D moves to another world, lists the bodies in its sensors and hands its outlines to the lights and drawings of 2D.": frozenset({"moveToWorld", "overlaps", "outlines"}),
                "A backend of 2D offers the parts of its shapes, which the fluids, the wind and the fractures of 2D read, and a mass of its own for a body, which every backend of 3D takes.": frozenset(
                    {"shapeParts", "massSettings"}
                ),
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
            },
            three_d_only_types={},
            three_d_only={},
        ),
        Pair(
            context="navigation",
            both_ways=True,
            flat_words=(("Circle", "Sphere"), ("Rect", "Box")),
            two_d_only_types={
                "NavGrid": "A grid of cells is the shape of the tile maps of 2D, while the worlds of 3D are meshes and open space.",
                "DijkstraMap": "A map of distances fills the cells of a grid of 2D.",
                "FlowField": "A flow field fills the cells of a grid of 2D.",
                "HierarchicalPathfinder": "Hierarchical path finding plans over the clusters of a grid of 2D.",
                "Avoidance": "Agents of 2D avoid each other without a mesh when a grid path or a flow field guides them, while every agent of 3D walks a mesh or flies through a volume.",
            },
            two_d_only={
                "The geometry of 2D is flat, so it takes polygons of points, while 3D takes triangles and solids.": frozenset({"addPolygon"}),
                "A box of 2D takes its center and its half extents with a rotation in its options, since `haylen.math` has no turned rectangle, while a box of 3D is an `Obb3D`.": frozenset(
                    {"halfExtents"}
                ),
            },
            three_d_only_types={
                "NavVolume": "A navigation volume fills the open space above the ground of a world of 3D for agents that fly or swim, which a flat world does not have.",
                "TeleportArc": "A teleport arc throws a parabola under gravity from a hand or a head of XR onto the floor of a world of 3D and its mesh, which a flat world does not have.",
            },
            three_d_only={
                "A mesh of 3D bakes from voxels, which the cell size, the height and the climb, the slope, the regions, the edges, the polygons and the detail of its settings shape, while a mesh of 2D triangulates its polygons exactly.": frozenset(
                    {
                        "cellHeight",
                        "agentHeight",
                        "agentRadius",
                        "agentMaxClimb",
                        "agentMaxSlope",
                        "regionMinArea",
                        "regionMergeArea",
                        "edgeMaxLength",
                        "edgeMaxError",
                        "polygonMaxVertices",
                        "detailSampleDistance",
                        "detailSampleMaxError",
                        "partition",
                        "filterLowObstacles",
                        "filterLedges",
                        "filterLowCeilings",
                    }
                ),
                "A mesh of 3D keeps its tiles as layers for obstacles only when its bake asks for it, since layers cost memory, while every mesh of 2D takes obstacles.": frozenset({"obstacles"}),
                "The geometry of 3D takes the triangles of meshes, terrain as a grid of heights, the solids of physics and volumes between a bottom and a top, which a flat world does not have.": frozenset(
                    {
                        "addMesh",
                        "indices",
                        "addHeightfield",
                        "heights",
                        "columns",
                        "rows",
                        "addCapsule",
                        "capsule",
                        "addCylinder",
                        "addVolume",
                        "outline",
                        "bottom",
                        "top",
                        "triangleCount",
                        "vertexCount",
                    }
                ),
                "A volume of 3D bakes into cells of open space and lists them.": frozenset({"buildVolume", "buildVolumeAsync", "cellCount", "cells"}),
                "An agent of 3D jumps over a link on an arc as high as its jump, which a flat world does not have.": frozenset({"jumpHeight"}),
                "The origin of a tree of 3D moves in a large world, so its meshes keep the place that they stand for, while a tree of 2D never moves its own.": frozenset({"meshOrigin", "origin"}),
            },
        ),
        Pair(
            context="spatial",
            both_ways=True,
            flat_words=(("QuadTree", "Octree"), ("Circle", "Sphere"), ("Rect", "Box")),
            two_d_only_types={
                "CellGrid": "The grid algorithms of 2D games work on a grid of integer cells, such as a tile map, which 3D has no counterpart of.",
                "UnionFind": "The union-find joins the regions of a grid of cells, such as islands, which 3D has no counterpart of.",
                "OverlapWorld": "An overlap world finds the boxes of fighters that reach each other, for games of 2D that resolve their own hits.",
            },
            two_d_only={
                "The grid algorithms of 2D games, ray casts on solid cells, lines and circles of cells, field of view, visibility polygons, flood fills and connected regions, work on the cells and the walls of a flat map.": frozenset(
                    {"raycastGrid", "line", "fieldOfView", "visibilityPolygon", "floodFill", "components", "background", "diagonal", "grid", "origin", "walls", "x", "y", "x1", "y1", "x2", "y2"}
                ),
            },
            three_d_only_types={
                "Bvh": "A hierarchy built by the surface area heuristic serves the static content of 3D scenes, which 2D finds with its other structures.",
                "MeshBvh": "The triangles of a mesh are 3D by nature.",
            },
            three_d_only={
                "A camera of 3D culls what it sees with a frustum, while a camera of 2D sees a rectangle that `query` takes.": frozenset({"queryFrustum", "frustum"}),
                "The cells of a loose octree reach past their edges, so an entry of 3D, which moves along one more axis, changes cell less often.": frozenset({"looseness"}),
            },
        ),
    )

    @staticmethod
    def translate(name: str, words: tuple[tuple[str, str], ...]) -> str:
        """Returns the name with each word of the pairs replaced, the capitalized word anywhere and the lowercase word at its start."""
        for word, other in words:
            name = name.replace(word, other)
            lowercase, other_lowercase = word[0].lower() + word[1:], other[0].lower() + other[1:]
            if name.startswith(lowercase):
                name = other_lowercase + name[len(lowercase) :]
        return name

    @staticmethod
    def outside(own: dict[str, set[str]], other: dict[str, set[str]], words: tuple[tuple[str, str], ...], only: Mapping[str, frozenset[str]], types: Mapping[str, str]) -> list[str]:
        """Returns the names of one reference that the other one lacks, besides the words and the types of one dimension alone."""
        alone = frozenset().union(*only.values())
        outside = []
        for name, sections in own.items():
            if name in other or DimensionVocabularyTest.translate(name, words) in other or name in alone or types.keys() >= sections:
                continue
            outside.append(f"{name} of {', '.join(sorted(sections))}")
        return sorted(outside)

    @pytest.mark.parametrize("pair", PAIRS, ids=lambda pair: pair.context)
    def test_the_references_of_2d_and_3d_name_one_idea_with_one_word(self, pair: Pair):
        folder = Repository.ROOT / "docs" / "lua-api"
        two_d = LuaReferenceNames.read(folder / f"{pair.context}2d.md", parameters=pair.both_ways)
        three_d = LuaReferenceNames.read(folder / f"{pair.context}3d.md", parameters=True)
        assert two_d and three_d, f"The references of {pair.context} hold no names."
        outside = DimensionVocabularyTest.outside(two_d, three_d, pair.flat_words, pair.two_d_only, pair.two_d_only_types)
        assert outside == [], (
            f"These names of the Lua reference of {pair.context} of 2D name no idea of 3D: {outside}. Use the word of 3D for the same idea, or list an idea that 2D alone has with its reason."
        )
        if not pair.both_ways:
            return
        solid_words = tuple((solid, flat) for flat, solid in pair.flat_words)
        outside = DimensionVocabularyTest.outside(three_d, two_d, solid_words, pair.three_d_only, pair.three_d_only_types)
        assert outside == [], (
            f"These names of the Lua reference of {pair.context} of 3D name no idea of 2D: {outside}. Use the word of 2D for the same idea, or list an idea that 3D alone has with its reason."
        )
