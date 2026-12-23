import re

from tests.support.namespace_scope import NamespaceScope


class LuaEntries:
    """Finds the C++ functions that the engine hands to Lua as function pointers, so a rule test checks that each one runs under the guard of the bindings, `Binding::guarded`, which turns a C++ exception into a Lua error. An entry takes the guard from the template that wraps it, such as `Binding::native`, or its whole body is one call of `Binding::guarded`. A function that may yield, which no guard may hold, keeps what can throw in a guard of its own around the call that yields, and a finalizer, whose name starts with `collect`, throws nothing."""

    DEFINITION = re.compile(r"\bint\s+(?:(?:\w+(?:<[^<>;{}]*>)?::)*)(\w+)\(lua_State\s*\*\s*\w*(?:,\s*int\s*\w*,\s*lua_KContext\s*\w*)?\)\s*\{")
    # Where the bindings hand a function to Lua: the lists of modules and methods, the builder of a bound type, the pushes of a function and the helpers that push the function they take.
    REGISTRATION = re.compile(
        r"\{\s*\"\",\s*&[^{}]*\}|(?:\.(?:function|property|meta|indexer|named)|\blua_pushc(?:function|closure)|\bBinding::(?:preload|replace)|\bModuleLoader::install|\bPickRegistry::remember|\bmakeAdapter)\([^;]*?\)(?=[;.,)])"
    )
    ADDRESS = re.compile(r"&\s*((?:\w+::)*)(\w+)\b(?=\s*(?:<[^;(){}]*>)?\s*[,)}>])")
    YIELD = re.compile(r"\blua_(?:callk|pcallk|yieldk?)\(")
    GUARDED = re.compile(r"^return\s+(?:(?:haylen::)?lua::)?Binding::guarded\(")

    def __init__(self, sources: dict[str, str]) -> None:
        self.code = {name: NamespaceScope.stripped(text) for name, text in sources.items()}
        self.bodies: dict[tuple[str, str], list[str]] = {}
        for name, text in self.code.items():
            for match in LuaEntries.DEFINITION.finditer(text):
                start = match.end() - 1
                self.bodies.setdefault((LuaEntries.stem(name), match.group(1)), []).append(text[start + 1 : NamespaceScope.matching_brace(text, start)].strip())

    @staticmethod
    def stem(name: str) -> str:
        """The class of a source, which its file is named after."""
        return name.rsplit("/", 1)[-1].split(".")[0]

    def body(self, name: str, scope: str, function: str) -> str | None:
        """The body of the function that an address in a source names, in the class of the source or in the class that the address names."""
        holder = scope.removesuffix("::").rsplit("::", 1)[-1] if scope else LuaEntries.stem(name)
        found = self.bodies.get((holder, function)) or self.bodies.get((LuaEntries.stem(name), function))
        return None if found is None else "\n".join(found)

    def registrations(self) -> list[tuple[str, str, str, bool]]:
        """The entries that the sources hand to Lua, each with its source, the class that its address names, its name and whether `Binding::native` wraps it, without the members that the other templates of the bindings take."""
        found = []
        for name, text in self.code.items():
            for registration in LuaEntries.REGISTRATION.finditer(text):
                for address in LuaEntries.ADDRESS.finditer(registration.group(0)):
                    before = registration.group(0)[: address.start()].replace("->", "")
                    depth = before.count("<") - before.count(">")
                    wrapped = depth == 1 and before.endswith("Binding::native<")
                    argument = before.count("(") - before.count(")") <= 1
                    if argument and (wrapped or depth == 0):
                        found.append((name, *address.groups(), wrapped))
        return found

    def problems(self, outside: dict[str, str]) -> list[str]:
        """The entries that no guard covers and the guards that hold a call that yields. The functions of `outside` stay out of the rule, each with its reason."""
        problems = set()
        for name, scope, function, wrapped in self.registrations():
            holder = scope.removesuffix("::").rsplit("::", 1)[-1] or LuaEntries.stem(name)
            body = self.body(name, scope, function)
            if holder == "Binding" or body is None or f"{holder}::{function}" in outside or function.startswith("collect"):
                continue
            if LuaEntries.YIELD.search(body) is not None:
                if wrapped:
                    problems.add(f"{name}: The entry {function} may yield under the guard that wraps it.")
                elif "throw " in LuaEntries.outside_guards(body):
                    problems.add(f"{name}: The entry {function} throws outside a guard.")
            elif not wrapped and LuaEntries.GUARDED.match(body) is None:
                problems.add(f"{name}: The entry {function} runs without a guard.")
        return sorted(problems)

    @staticmethod
    def outside_guards(body: str) -> str:
        """The body of a function without the blocks that run under a guard of their own."""
        while (guard := re.search(r"Binding::guarded\([^{]*\{", body)) is not None:
            start = guard.end() - 1
            body = body[: guard.start()] + body[NamespaceScope.matching_brace(body, start) + 1 :]
        return body
