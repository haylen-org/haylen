import re
from collections.abc import Iterator, Mapping
from pathlib import Path
from typing import ClassVar

from clang.cindex import AccessSpecifier, Config, Cursor, CursorKind, Diagnostic, Index, TranslationUnit, TypeKind

from haylen.core.errors.build_error import BuildError
from haylen.core.tooling_context import ToolingContext
from haylen.engine.api_fact import ApiFact
from haylen.toolchains.llvm import Llvm


class CppApi:
    """The facts of the public C++ headers, read by the library of the Clang of this machine: types, functions with the types and defaults of their parameters, fields with their defaults, values and aliases, all by their full names. Private members and the bodies of functions stay out, and so do the clients and providers that the contract generates, whose description holds their facts."""

    ROOTS = ("engine/include", "engine/lua/include")
    FOLDER = "haylen"
    # What starts every file that `haylen engine contract` writes.
    GENERATED = '// The command "haylen engine contract" generates this file'
    # The headers of dependencies that the public headers include, with what the declarations need of them, so the check runs without a configured build.
    STAND_INS: ClassVar[dict[str, str]] = {
        "nlohmann/json.hpp": """#pragma once
#include <exception>
namespace nlohmann {
class json { public: class iterator {}; class const_iterator {}; class exception : public std::exception {}; enum class value_t { null }; json(); json(decltype(nullptr)); static json object(); static json array(); };
class ordered_json {};
}
""",
        "varn/dataview/DataView.h": "#pragma once\nnamespace varn::dataview { class DataView {}; }\n",
        "lua.hpp": """#pragma once
struct lua_State;
struct lua_Debug;
struct luaL_Reg;
constexpr int LUA_NOREF = -2;
using lua_Integer = long long;
using lua_Number = double;
using lua_KContext = long long;
using lua_CFunction = int (*)(lua_State*);
using lua_KFunction = int (*)(lua_State*, int, lua_KContext);
""",
    }
    TYPES: ClassVar[dict[CursorKind, str]] = {
        CursorKind.CLASS_DECL: "class",
        CursorKind.STRUCT_DECL: "class",
        CursorKind.CLASS_TEMPLATE: "class template",
        CursorKind.ENUM_DECL: "enum",
    }
    FUNCTIONS = frozenset({CursorKind.CXX_METHOD, CursorKind.CONSTRUCTOR, CursorKind.FUNCTION_TEMPLATE, CursorKind.FUNCTION_DECL, CursorKind.CONVERSION_FUNCTION})
    FIELDS = frozenset({CursorKind.FIELD_DECL, CursorKind.VAR_DECL})
    ALIASES = frozenset({CursorKind.TYPE_ALIAS_DECL, CursorKind.TYPEDEF_DECL})

    def __init__(self, context: ToolingContext, root: Path, left_out: re.Pattern[str]) -> None:
        """The headers of the repository at `root` besides those whose path, such as `haylen/3d/physics/Body3D.hpp`, matches `left_out`."""
        self.context = context
        self.root = root
        self.left_out = left_out

    def headers(self) -> dict[str, Path]:
        """The public headers by the path that a source includes them with."""
        found = {}
        for root in CppApi.ROOTS:
            folder = self.root / root
            for path in sorted((folder / CppApi.FOLDER).rglob("*.hpp")):
                name = path.relative_to(folder).as_posix()
                if self.left_out.search(name) is None and not path.read_text(encoding="utf-8").startswith(CppApi.GENERATED):
                    found[name] = path
        return found

    def facts(self) -> dict[str, list[ApiFact]]:
        """The facts by the context that holds them, such as `net` or `2d/physics`."""
        headers = self.headers()
        if not headers:
            return {}
        contexts = {str(path.resolve()): Path(name).parent.relative_to(CppApi.FOLDER).as_posix() for name, path in headers.items()}
        found: dict[str, list[ApiFact]] = {}
        for cursor in self.parse(headers).cursor.get_children():
            for context, fact in self.declared(cursor, "", None, contexts):
                found.setdefault(context, []).append(fact)
        return {context: list(dict.fromkeys(facts)) for context, facts in found.items()}

    def parse(self, headers: Mapping[str, Path]) -> TranslationUnit:
        library, arguments = Llvm.library(self.context)
        if not Config.loaded:
            Config.set_library_file(str(library))
        source = "haylen-public-api.cpp"
        stand_ins = self.root / "haylen-stand-ins"
        files = [(source, "".join(f'#include "{name}"\n' for name in headers)), *((str(stand_ins / name), text) for name, text in CppApi.STAND_INS.items())]
        folders = [argument for folder in (*(self.root / root for root in CppApi.ROOTS), stand_ins) for argument in ("-I", str(folder))]
        unit = Index.create().parse(source, args=["-xc++", "-std=c++20", *arguments, *folders], unsaved_files=files, options=TranslationUnit.PARSE_SKIP_FUNCTION_BODIES)
        errors = [str(problem) for problem in unit.diagnostics if problem.severity >= Diagnostic.Error]
        if errors:
            raise BuildError("Clang could not read the public headers. The first problems follow.", details="\n".join(errors[:10]))
        return unit

    def declared(self, cursor: Cursor, scope: str, parent: ApiFact | None, contexts: Mapping[str, str]) -> Iterator[tuple[str, ApiFact]]:
        """The facts of a declaration of the public headers and of what it holds, each with its context."""
        file = cursor.location.file
        context = contexts.get(str(Path(file.name).resolve())) if file is not None else None
        if context is None or cursor.access_specifier is AccessSpecifier.PRIVATE:
            return
        # A member that a header defines below its class is a fact of the class, which declares it.
        if cursor.semantic_parent != cursor.lexical_parent:
            return
        name = f"{scope}::{cursor.spelling}" if scope else cursor.spelling
        above = parent.text if parent is not None else None
        kind = cursor.kind
        if kind is CursorKind.NAMESPACE:
            for inner in cursor.get_children():
                yield from self.declared(inner, name, None, contexts)
        elif kind in CppApi.TYPES and cursor.is_definition():
            base = ApiFact(f"{name} {CppApi.TYPES[kind]}", above)
            yield context, base
            for inner in cursor.get_children():
                yield from self.declared(inner, name, base, contexts)
        elif kind is CursorKind.CXX_BASE_SPECIFIER:
            yield context, ApiFact(f"{above} extends {cursor.type.spelling}", above)
        elif kind is CursorKind.ENUM_CONSTANT_DECL:
            yield context, ApiFact(f"{name} value", above)
        elif kind in CppApi.FUNCTIONS:
            for fact in CppApi.function(cursor, scope, above):
                yield context, fact
        elif kind in CppApi.FIELDS:
            base = ApiFact(f"{name} field {cursor.type.spelling}", above)
            yield context, base
            default = CppApi.default(cursor)
            if default is not None:
                yield context, ApiFact(f"{base.text} default {default}", base.text)
        elif kind in CppApi.ALIASES:
            yield context, ApiFact(f"{name} alias {cursor.underlying_typedef_type.spelling}", above)

    @staticmethod
    def function(cursor: Cursor, scope: str, parent: str | None) -> Iterator[ApiFact]:
        """A function by the types of its parameters, which tell its overloads apart. Whoever implements an interface has to give each pure function."""
        marks = [mark for mark, holds in (("static", cursor.is_static_method()), ("const", cursor.is_const_method())) if holds]
        # The type that `auto` stands for names the insides of the standard library of the machine, which differ between systems.
        result = "auto" if cursor.result_type.kind == TypeKind.AUTO else cursor.result_type.spelling
        base = ApiFact(" ".join([f"{scope}::{cursor.displayname} -> {result}", *marks]), parent)
        yield base
        if cursor.is_pure_virtual_method():
            yield base.needed()
        parameters = [child for child in cursor.get_children() if child.kind is CursorKind.PARM_DECL]
        for place, parameter in enumerate(parameters, start=1):
            default = CppApi.default(parameter)
            if default is not None:
                yield ApiFact(f"{base.text} default {place} {default}", base.text)

    @staticmethod
    def default(cursor: Cursor) -> str | None:
        """The text of the value that a declaration gives, or none."""
        tokens = [token.spelling for token in cursor.get_tokens()]
        if "=" in tokens:
            return " ".join(tokens[tokens.index("=") + 1 :])
        # A field may take its value in braces alone, such as `views{}`.
        if tokens and tokens[-1] == "}" and "{" in tokens and cursor.kind is CursorKind.FIELD_DECL:
            return " ".join(tokens[tokens.index("{") :])
        return None
