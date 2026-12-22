import re
from typing import ClassVar


class ContractNames:
    """How the names of the description become the names of the C boundary and the C++ layer: `Log.Record` of the context `core` is `HaylenCoreLogRecord` in C, `HAYLEN_CORE_LOG_RECORD` in its constants, and `core::LogClient::Record` in C++."""

    # A word, where a digit followed by a capital `D` and its own digits ends one, such as `Maps2D` and `direct3D12`, so the dimension stays with its word.
    WORD = re.compile(r"[A-Z]+(?=[A-Z][a-z0-9]|$)|[A-Z]?[a-z0-9]+(?:(?<=[0-9])D[0-9]*(?![a-z]))?|[A-Z]+")
    # The dimension that a context of one dimension ends with, such as `procedural2d`.
    DIMENSION = re.compile(r"^([a-z][a-z0-9]*?)([23]d)$")
    # The contexts that are of one dimension by nature and keep their names, such as the reader of Tiled maps.
    NATURAL_DIMENSIONS: ClassVar[dict[str, str]] = {"tiled": "2d", "gltf": "3d"}

    @staticmethod
    def pascal(name: str) -> str:
        return name[:1].upper() + name[1:]

    @staticmethod
    def upper(name: str) -> str:
        """The name in upper case with underscores between its words, such as `NOT_FOUND` for `notFound`."""
        return "_".join(word.upper() for word in ContractNames.WORD.findall(name))

    @staticmethod
    def folder(context: str) -> str:
        """The folder of the headers of a context under `haylen/`, the folder of its namespace: a context of one dimension lies in the folder of its dimension under its name without it, such as `2d/procedural` for `procedural2d`, a context that is of one dimension by nature keeps its name there, such as `2d/tiled`, and every other context lies in the folder of its name, such as `core`."""
        found = ContractNames.DIMENSION.match(context)
        if found:
            return f"{found.group(2)}/{found.group(1)}"
        if context in ContractNames.NATURAL_DIMENSIONS:
            return f"{ContractNames.NATURAL_DIMENSIONS[context]}/{context}"
        return context

    @staticmethod
    def context(context: str) -> str:
        """The name of a context in the names of the C boundary, with the dimension of a context of one dimension in capitals, such as `Procedural2D`."""
        found = ContractNames.DIMENSION.match(context)
        if found:
            return ContractNames.pascal(found.group(1)) + found.group(2).upper()
        return ContractNames.pascal(context)

    @staticmethod
    def c_type(context: str, owner: str | None, name: str) -> str:
        return "Haylen" + ContractNames.context(context) + (owner or "") + name

    @staticmethod
    def c_constant(context: str, owner: str | None, name: str) -> str:
        return "_".join(part for part in ("HAYLEN", ContractNames.upper(context), ContractNames.upper(owner or ""), ContractNames.upper(name)) if part)

    @staticmethod
    def scope(context: str, namespace: str) -> str:
        """How code of the C++ layer of a context names a namespace of the engine, such as `core::` or `math::`. The core names them by their short names, and every other context names them in full, since a context may hold a namespace of the same short name, such as `haylen::lua::core`."""
        return f"{namespace}::" if context == "core" else f"haylen::{namespace}::"

    @staticmethod
    def c_header(context: str) -> str:
        return f"Haylen{ContractNames.context(context)}.h"

    @staticmethod
    def qualified(context: str, owner: str | None, name: str) -> str:
        """The qualified name of an entry, which names it at run time, such as `haylen.core.Log.Record`."""
        return ".".join(part for part in ("haylen", context, owner, name) if part)

    @staticmethod
    def stage(context: str, name: str) -> str:
        """The qualified name of a stage, `haylen.stage.update` for the stages of the frame that the core describes and `haylen.physics3d.step` for a stage of another context."""
        return f"haylen.stage.{name}" if context == "core" else f"haylen.{context}.{name}"

    @staticmethod
    def stage_constant(context: str, name: str) -> str:
        """The C constant of the name of a stage, such as `HAYLEN_STAGE_UPDATE` or `HAYLEN_PHYSICS3D_STAGE_STEP`."""
        prefix = "HAYLEN" if context == "core" else f"HAYLEN_{ContractNames.upper(context)}"
        return f"{prefix}_STAGE_{ContractNames.upper(name)}"

    @staticmethod
    def struct_id(qualified: str) -> int:
        """The id of a struct type, the 64-bit FNV-1a hash of its qualified name."""
        value = 0xCBF29CE484222325
        for byte in qualified.encode("utf-8"):
            value ^= byte
            value = (value * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
        return value

    @staticmethod
    def client(name: str) -> str:
        return f"{name}Client"

    @staticmethod
    def provider(name: str) -> str:
        return f"{name}Provider"

    @staticmethod
    def scripted(name: str) -> str:
        """The class of the Lua layer that gives the provider of a service or an interface from a Lua table, named after the provider it derives from, such as `ScriptedLogProvider`, so no hand-written class of the Lua layer takes its name."""
        return f"Scripted{ContractNames.provider(name)}"
