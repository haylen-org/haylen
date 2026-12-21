from pathlib import Path

from haylen.core.repository import Repository
from haylen.scaffold.plugin_scaffold import PluginScaffold
from tests.support.namespace_scope import NamespaceScope
from tests.support.source_scope import SourceScope
from tests.support.tracked_files import TrackedFiles


class SourceScopeTest:
    """Every source of the repository, in every language, keeps each function in a type and each type in a file of its own named after it, so nothing is anonymous or loose. The readers take every tracked file, the `.in` files that the build fills and the plugin template with its tokens replaced, as `haylen plugin new` writes it. The only functions outside a type are the entry points whose names the platform or the language dictates, which have C linkage or are `main`, `WinMain`, the JNI entry points or the replacements of the global allocation functions, and the functions of a source of C, which all have C linkage."""

    C_FAMILY = frozenset({".h", ".hpp", ".c", ".cpp", ".m", ".mm"})

    @staticmethod
    def sources(*suffixes: str) -> dict[str, str]:
        """The tracked sources of the suffixes, by the path they have once the build fills a `.in` file and `haylen plugin new` replaces the tokens of the plugin template, with their text."""
        tokens = PluginScaffold.tokens("sample-plugin")
        found = {}
        for name in TrackedFiles.names():
            path = PluginScaffold.substitute(name.removesuffix(".in"), tokens)
            if Path(path).suffix in suffixes:
                found[path] = PluginScaffold.substitute((Repository.ROOT / name).read_text(encoding="utf-8"), tokens)
        return found

    def test_c_and_cpp_declare_no_function_or_variable_at_namespace_scope(self):
        problems = []
        for name, text in SourceScopeTest.sources(*SourceScopeTest.C_FAMILY).items():
            problems += [f"{name} declares {problem} at namespace scope." for problem in NamespaceScope.problems(text, Path(name).suffix in (".c", ".h"))]
        assert problems == []

    def test_each_cpp_header_defines_one_type_and_every_cpp_type_lives_in_a_named_namespace(self):
        problems = []
        for name, text in SourceScopeTest.sources(".hpp", ".cpp", ".mm").items():
            code = NamespaceScope.stripped(text)
            if name.endswith(".hpp"):
                problems += [f"{name} defines {problem}." for problem in SourceScope.cpp_problems(code)]
            problems += [f'{name} defines the type "{found}" outside a named namespace.' for found in SourceScope.global_types(code)]
        assert problems == []

    def test_each_objective_c_header_declares_one_interface_with_the_prefix_of_the_engine(self):
        problems = []
        for name, text in SourceScopeTest.sources(".h").items():
            prefix = "Haylen" if name.startswith("engine/") else ""
            problems += [f"{name} declares {problem}." for problem in SourceScope.objective_c_problems(text, prefix)]
        assert problems == []

    def test_each_swift_file_holds_the_one_type_it_is_named_after(self):
        problems = []
        for name, text in SourceScopeTest.sources(".swift").items():
            problems += [f"{name} declares {problem}." for problem in SourceScope.swift_problems(text, name)]
        assert problems == []

    def test_each_kotlin_and_java_file_holds_the_one_class_it_is_named_after(self):
        problems = []
        for name, text in SourceScopeTest.sources(".kt").items():
            problems += [f"{name} declares {problem}." for problem in SourceScope.kotlin_problems(text, name)]
        for name, text in SourceScopeTest.sources(".java").items():
            problems += [f"{name} declares {problem}." for problem in SourceScope.java_problems(text, name)]
        assert problems == []

    def test_each_lua_file_keeps_its_helpers_in_the_table_of_its_module(self):
        problems = []
        for name, text in SourceScopeTest.sources(".lua").items():
            problems += [f"{name} declares {problem} at its top level." for problem in SourceScope.lua_problems(text)]
        assert problems == []

    def test_the_cpp_readers_find_what_the_rules_forbid(self):
        source = """
            namespace haylen::core {
            namespace {
            constexpr std::array<int, 2> kValues = {1, 2};
            } // namespace
            static bool ready;
            void helper(int value) {}
            auto twice = [](int value) { return value * 2; };
            bool operator==(const Clock&, const Clock&);
            void (*callback)(int) = nullptr;
            Clock::Clock() : ticks{0}, rate(1) {}
            Clock& Clock::operator=(Clock&& other) noexcept { return *this; }
            const int Clock::kLimit = 3;
            class Timer { void tick() {} };
            TEST_F(ClockTest, Ticks) { EXPECT_TRUE(ready); }
            } // namespace haylen::core
            int main() { return 0; }
            void* operator new(std::size_t size) { return std::malloc(size); }
            extern "C" void native_init(void*) {}
        """
        assert NamespaceScope.problems("static int count;\nstatic void step(void) {}\nint haylen_plugin_counter(void) { return 0; }", c_source=True) == []
        assert NamespaceScope.problems(source) == [
            "an anonymous namespace",
            'the variable "kValues"',
            'the variable "ready"',
            'the function "helper"',
            'the variable "twice"',
            'the function "operator=="',
            'the variable "callback"',
        ]

        header = (
            "namespace haylen::lua {\n"
            "struct Holder { int value; };\n"
            'template <> struct Type<Holder> { static constexpr const char* kName = "haylen.Holder"; };\n'
            "#if defined(ONE)\n"
            "class Binding final { void install(); };\n"
            "#else\n"
            "class Binding final { void install(); };\n"
            "#endif\n"
            "} // namespace haylen::lua\n"
            "class Loose { int value; };\n"
            'extern "C" { struct Record { int value; }; }\n'
        )
        code = NamespaceScope.stripped(header)
        assert SourceScope.cpp_problems(code) == ["the 4 types Holder, Binding, Loose, Record"]
        assert SourceScope.global_types(code) == ["Loose", "Record"]

    def test_the_objective_c_reader_finds_what_the_rule_forbids(self):
        header = """
            // @interface InComment : NSObject
            @interface SDL_uikitviewcontroller : UIViewController
            @end
            @interface HaylenRootViewController : SDL_uikitviewcontroller
            @end
            @interface HaylenRootViewController ()
            @end
            @protocol HaylenDelegate <NSObject>
            @end
            @interface Overlay : NSObject
            @end
        """
        assert SourceScope.objective_c_problems(header, "Haylen") == ['the interface "Overlay" without the prefix "Haylen"', "the 3 interfaces HaylenRootViewController, HaylenDelegate, Overlay"]

    def test_the_swift_reader_finds_what_the_rule_forbids(self):
        source = (
            "import Foundation\n"
            "\n"
            "// func inComment() {}\n"
            "let shared = Player()\n"
            "private func helper() {}\n"
            "#if os(macOS)\n"
            "final class Player: NSObject {\n"
            '    func play() { print("\\(name("a"))") }\n'
            "}\n"
            "#else\n"
            "final class Player: NSObject {}\n"
            "#endif\n"
            "extension Player: Sendable {}\n"
            "struct Track {}\n"
            "extension Track {}\n"
        )
        assert SourceScope.swift_problems(source, "Sources/Player.swift") == [
            'the declaration "shared"',
            'the function "helper"',
            'the types Player, Track instead of "Player" alone',
            'an extension of "Track"',
        ]
        assert SourceScope.swift_problems("extension HaylenScreen {\n    func emit() {}\n}\n", "HaylenScreen+Async.swift") == []
        assert SourceScope.swift_problems("struct Failure: Error {}\nextension HaylenScreen {}\n", "HaylenScreen+Async.swift") == ["the types Failure in a file of extensions"]

    def test_the_kotlin_and_java_readers_find_what_the_rules_forbid(self):
        kotlin = """
            package com.haylen.plugins.sample

            const val TAG = "sample"
            private fun helper(value: Int) = value * 2
            typealias Handler = (String) -> Unit

            class SamplePlugin(
                val name: String,
            ) : HaylenPlugin() {
                fun log(uri: String) = Log.i(TAG, "Opened ${if (uri.isEmpty()) "nothing" else "\\"$uri\\""}.")
            }
            object Registry {}
        """
        assert SourceScope.kotlin_problems(kotlin.replace("\n            ", "\n"), "SamplePlugin.kt") == [
            'the declaration "TAG"',
            'the function "helper"',
            'the declaration "Handler"',
            'the types SamplePlugin, Registry instead of "SamplePlugin" alone',
        ]
        assert SourceScope.java_problems("package dev.haylen;\n\npublic final class Gamepads {\n    static class Pad {}\n}\nclass Extra {}\n", "Gamepads.java") == [
            'the types Gamepads, Extra instead of "Gamepads" alone'
        ]

    def test_the_lua_reader_finds_what_the_rule_forbids(self):
        source = """
local Menu = {}
local code = [[
local function shown() end
]]
-- local function inComment() end
--[[
local function inLongComment() end
]]
local function helper() end
local twice = function(value) return value * 2 end
function loose() end
function Menu.open() end
function Menu:close() end
return Menu
"""
        assert SourceScope.lua_problems(source) == ['the function "helper"', 'the function "twice"', 'the function "loose"']
