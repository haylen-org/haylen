import re
from dataclasses import dataclass
from typing import ClassVar


@dataclass(frozen=True)
class ContractType:
    """A value kind of the contract as the description writes it, such as `string`, `list<u32>` or `struct<Record>`, with the type it names for the kinds that take one. A `mutableList<T>` is a list whose items the call may change in place."""

    kind: str
    argument: str | None = None
    item: ContractType | None = None
    mutable: bool = False

    # The kinds that take no argument, with the C type of each.
    SCALARS: ClassVar[dict[str, str]] = {
        "bool": "bool",
        "i32": "int32_t",
        "u32": "uint32_t",
        "i64": "int64_t",
        "u64": "uint64_t",
        "char": "uint32_t",
        "f32": "float",
        "f64": "double",
        "string": "HaylenString",
        "bytes": "HaylenBytes",
        "name": "HaylenName",
        "vec2": "HaylenVec2",
        "vec3": "HaylenVec3",
        "vec4": "HaylenVec4",
        "dvec3": "HaylenDVec3",
        "quat": "HaylenQuat",
        "mat3": "HaylenMat3",
        "mat4": "HaylenMat4",
        "rect": "HaylenRect",
        "color": "HaylenColor",
        "transform2d": "HaylenTransform2D",
        "box3d": "HaylenBox3D",
        "variant": "HaylenVariant",
        "callVariant": "HaylenVariant",
        "view": "varn_dataview*",
        "owner": "HaylenOwner",
        "instance": "HaylenInstance",
        "kernel": "const HaylenKernel*",
    }
    # The C++ type of each kind that takes no argument.
    CPP_SCALARS: ClassVar[dict[str, str]] = {
        "bool": "bool",
        "i32": "std::int32_t",
        "u32": "std::uint32_t",
        "i64": "std::int64_t",
        "u64": "std::uint64_t",
        "char": "char32_t",
        "f32": "float",
        "f64": "double",
        "string": "std::string_view",
        "bytes": "std::span<const std::byte>",
        "name": "HaylenName",
        "vec2": "math::Vec2",
        "vec3": "math::Vec3",
        "vec4": "math::Vec4",
        "dvec3": "math::DVec3",
        "quat": "math::Quat",
        "mat3": "math::Mat3",
        "mat4": "math::Mat4",
        "rect": "math::Rect2D",
        "color": "math::Color",
        "transform2d": "math::Transform2D",
        "box3d": "math::Box3D",
        "variant": "core::Variant",
        "callVariant": "core::Variant",
        "view": "varn_dataview*",
        "owner": "HaylenOwner",
        "instance": "HaylenInstance",
        "kernel": "const HaylenKernel*",
    }
    # The kinds whose C and C++ forms differ, which `core::ContractValues` converts.
    CONVERTED: ClassVar[frozenset[str]] = frozenset({"string", "bytes", "vec2", "vec3", "vec4", "dvec3", "quat", "mat3", "mat4", "rect", "color", "transform2d", "box3d", "variant", "callVariant"})
    # The kinds that hold a value of any kind, the one that its receiver may keep and the one that lasts for its call and so also holds an object.
    VARIANTS: ClassVar[frozenset[str]] = frozenset({"variant", "callVariant"})
    # The kinds that take the name of a type or an interface of the description.
    NAMED: ClassVar[frozenset[str]] = frozenset({"enum", "struct", "object", "handle", "callback", "sink"})
    PATTERN = re.compile(r"^(\w+)(?:<(.+)>)?$")

    @staticmethod
    def parse(text: str) -> ContractType | None:
        """Reads a type of the description, or nothing for text that names no value kind."""
        match = ContractType.PATTERN.match(text.strip())
        if not match:
            return None
        kind, argument = match.group(1), match.group(2)
        if argument is None:
            return ContractType(kind) if kind in ContractType.SCALARS else None
        if kind in ("list", "mutableList"):
            item = ContractType.parse(argument)
            return ContractType("list", item=item, mutable=kind == "mutableList") if item is not None and item.kind != "list" else None
        if kind in ContractType.NAMED and re.fullmatch(r"[A-Za-z][\w.]*", argument):
            return ContractType(kind, argument=argument)
        return None

    def items(self, c_type: str) -> str:
        """The C type of the items of a list whose item has the C type `c_type`, which a call changes in place in a mutable list and only reads in any other, whose pointer items, such as data views, stay pointers the receiver may take a reference through."""
        if self.mutable:
            return c_type
        return f"{c_type} const" if c_type.endswith("*") else f"const {c_type}"

    def conversion(self, direction: str) -> str:
        """The function of `core::ContractValues` that converts a value of a converted kind in the `direction` `to` or `from` its C form."""
        return f"{direction}CallVariant" if self.kind == "callVariant" else f"{direction}C"

    def text(self) -> str:
        if self.item is not None:
            return f"{'mutableList' if self.mutable else 'list'}<{self.item.text()}>"
        return self.kind if self.argument is None else f"{self.kind}<{self.argument}>"
