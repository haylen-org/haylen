import json
import shutil
from pathlib import Path
from typing import Any, ClassVar

from haylen.contract.contract_boundary import ContractBoundary
from haylen.contract.contract_description import ContractDescription
from haylen.core.repository import Repository


class ContractFixture:
    """A description of a contract with every kind of value and entry, which the tests of the generator and of its writers read."""

    KINDS: ClassVar[list[tuple[str, str, str]]] = [
        ("bool", "bool flag", "bool flag{};"),
        ("i32", "int32_t small", "std::int32_t small{};"),
        ("u32", "uint32_t count", "std::uint32_t count{};"),
        ("i64", "int64_t large", "std::int64_t large{};"),
        ("u64", "uint64_t huge", "std::uint64_t huge{};"),
        ("char", "uint32_t letter", "char32_t letter{};"),
        ("f32", "float ratio", "float ratio{};"),
        ("f64", "double precise", "double precise{};"),
        ("string", "HaylenString label", "std::string_view label{};"),
        ("bytes", "HaylenBytes data", "std::span<const std::byte> data{};"),
        ("name", "HaylenName tag", "HaylenName tag{};"),
        ("vec2", "HaylenVec2 position", "haylen::math::Vec2 position{};"),
        ("vec3", "HaylenVec3 normal", "haylen::math::Vec3 normal{};"),
        ("vec4", "HaylenVec4 plane", "haylen::math::Vec4 plane{};"),
        ("dvec3", "HaylenDVec3 place", "haylen::math::DVec3 place{};"),
        ("quat", "HaylenQuat rotation", "haylen::math::Quat rotation{};"),
        ("mat3", "HaylenMat3 basis", "haylen::math::Mat3 basis{};"),
        ("mat4", "HaylenMat4 transform", "haylen::math::Mat4 transform{};"),
        ("rect", "HaylenRect area", "haylen::math::Rect2D area{};"),
        ("color", "HaylenColor tint", "haylen::math::Color tint{};"),
        ("transform2d", "HaylenTransform2D placement", "haylen::math::Transform2D placement{};"),
        ("box3d", "HaylenBox3D region", "haylen::math::Box3D region{};"),
        ("variant", "HaylenVariant value", "haylen::core::Variant value{};"),
        ("view", "varn_dataview* memory", "varn_dataview* memory = nullptr;"),
        ("owner", "HaylenOwner lifetime", "HaylenOwner lifetime{};"),
        ("instance", "HaylenInstance target", "HaylenInstance target{};"),
        ("handle<Shape>", "HaylenHandle shape", "HaylenHandle shape{};"),
        ("enum<Mode>", "uint32_t mode", "ShapesClient::Mode mode{};"),
        ("struct<Point>", "HaylenTestShapesPoint corner", "ShapesClient::Point corner{};"),
        ("object<Painter>", "HaylenObject painter", "PainterClient painter{};"),
        ("callback<Point>", "HaylenCallback moved", "HaylenCallback moved{};"),
        ("sink<Point>", "HaylenSink points", "HaylenSink points{};"),
        ("list<u32>", "const uint32_t* indices", "std::span<const uint32_t> indices{};"),
    ]

    @staticmethod
    def field(kind: str, declaration: str) -> dict[str, str]:
        name = declaration.rsplit(" ", 1)[1].lstrip("*")
        if kind.startswith("list<"):
            name = "indices"
        return {"name": name, "type": kind, "documentation": "A field."}

    @staticmethod
    def document() -> dict[str, Any]:
        fields = [ContractFixture.field(kind, declaration) for kind, declaration, _ in ContractFixture.KINDS]
        return {
            "context": "test",
            "documentation": "A context of the tests.",
            "enums": [{"name": "Side", "documentation": "A side.", "values": [{"name": "left", "documentation": "The left."}, {"name": "right", "documentation": "The right."}]}],
            "structs": [{"name": "Size", "documentation": "A size.", "fields": [{"name": "width", "type": "f32", "documentation": "The width."}]}],
            "interfaces": [
                {
                    "name": "Painter",
                    "documentation": "Paints shapes.",
                    "functions": [
                        {
                            "name": "paint",
                            "documentation": "Paints a point.",
                            "thread": "frame",
                            "errors": ["unsupported"],
                            "parameters": [{"name": "point", "type": "struct<Shapes.Point>", "documentation": "The point."}],
                        }
                    ],
                }
            ],
            "services": [
                {
                    "name": "Shapes",
                    "kind": "registry",
                    "documentation": "Holds shapes.",
                    "enums": [{"name": "Mode", "documentation": "A mode.", "values": [{"name": "fill", "documentation": "Fills."}, {"name": "stroke", "documentation": "Strokes."}]}],
                    "structs": [
                        {"name": "Point", "documentation": "A point.", "fields": [{"name": "x", "type": "f32", "documentation": "The x."}]},
                        {"name": "Everything", "documentation": "Every kind.", "fields": fields},
                    ],
                    "events": [
                        {
                            "name": "Moved",
                            "documentation": "A shape moved.",
                            "fields": [
                                {"name": "distance", "type": "f64", "documentation": "The distance."},
                                {"name": "label", "type": "string", "documentation": "The label."},
                                {"name": "position", "type": "vec2", "documentation": "The position."},
                            ],
                        }
                    ],
                    "functions": [
                        {"name": "getCount", "documentation": "Counts.", "thread": "any", "errors": [], "parameters": [], "returns": {"type": "u32", "documentation": "The count."}},
                        {
                            "name": "find",
                            "documentation": "Finds.",
                            "thread": "frame",
                            "errors": ["notFound"],
                            "parameters": [{"name": "label", "type": "string", "documentation": "The label."}],
                            "returns": {"type": "struct<Point>", "documentation": "The point."},
                        },
                        {
                            "name": "createShape",
                            "documentation": "Creates.",
                            "thread": "frame",
                            "errors": ["invalid", "unsupported"],
                            "parameters": [{"name": "options", "type": "struct<Everything>", "documentation": "The options."}],
                            "returns": {"type": "handle<Shape>", "documentation": "The shape."},
                        },
                        {"name": "fill", "documentation": "Fills.", "thread": "frame", "errors": [], "parameters": [{"name": "indices", "type": "list<u32>", "documentation": "The indices."}]},
                        {"name": "getBounds", "documentation": "Measures.", "thread": "any", "errors": [], "parameters": [], "returns": {"type": "struct<Point>", "documentation": "The bounds."}},
                        {"name": "getValue", "documentation": "Reads.", "thread": "frame", "errors": ["invalid"], "parameters": [], "returns": {"type": "variant", "documentation": "The value."}},
                        {"name": "share", "documentation": "Shares.", "thread": "frame", "errors": [], "parameters": [{"name": "memories", "type": "list<view>", "documentation": "The memories."}]},
                    ],
                }
            ],
        }

    @staticmethod
    def folder(tmp_path: Path, documents: list[dict[str, Any]], version: int = 3) -> Path:
        """Writes a description of the documents with the version and the digest that match it."""
        folder = tmp_path / "engine" / "contract"
        folder.mkdir(parents=True)
        boundary = tmp_path / "engine" / "include" / "haylen" / "contract" / "HaylenContract.h"
        boundary.parent.mkdir(parents=True)
        shutil.copy(Repository.ENGINE / "include" / "haylen" / "contract" / "HaylenContract.h", boundary)
        for document in documents:
            (folder / f"{document['context']}.json").write_text(json.dumps(document), encoding="utf-8")
        digest = ContractDescription.digest_of(folder, ContractBoundary.headers(tmp_path / "engine" / "include"))
        (folder / "contract.json").write_text(json.dumps({"version": version, "digest": digest}), encoding="utf-8")
        (tmp_path / ".clang-format").write_text((Repository.ROOT / ".clang-format").read_text(encoding="utf-8"), encoding="utf-8")
        return folder

    @staticmethod
    def description(tmp_path: Path, documents: list[dict[str, Any]]) -> ContractDescription:
        folder = ContractFixture.folder(tmp_path, documents)
        return ContractDescription.load(folder, ContractBoundary.headers(folder.parent / "include"), "engine/contract")
