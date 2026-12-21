import json
import re
from pathlib import Path
from typing import ClassVar

from haylen.core.repository import Repository
from tests.support.script_scope import ScriptScope
from tests.support.tracked_files import TrackedFiles


class ScriptScopeTest:
    """Every script of the repository, of the web runtime, the template of the web backend, the web modules of plugins, the browser checks and the pages that hold scripts, holds classes, its imports and the one entry that the platform dictates, which forwards to a class, so no function, variable or immediately invoked function lives at its top level, and no module imports a module that imports it back, through a file next to it or the module of a plugin. The two sides of the web runtime meet through declared objects: the page side alone writes the API of `Module.haylen`, and the engine side only reads the options that the page sets there."""

    # The tokens of the plugin template, which become code once "plugin new" replaces them.
    TEMPLATE_TOKENS: ClassVar[dict[str, str]] = {"{{ID}}": "sample-plugin", "{{NAME}}": "SamplePlugin", "{{TITLE}}": "Sample Plugin"}
    RUNTIME = Repository.ROOT / "engine" / "platform" / "web" / "haylen-runtime.js"
    PAGE = Repository.ROOT / "engine" / "platform" / "web" / "haylen-page.js"
    WRITES_PAGE_OBJECT = re.compile(r"\b(?:Module\.haylen|this\.options|options)(?:\.\w+)+\s*=[^=]")

    @staticmethod
    def rendered(text: str) -> str:
        for token, value in ScriptScopeTest.TEMPLATE_TOKENS.items():
            text = text.replace(token, value)
        return text

    def test_every_script_holds_classes_and_its_entry(self):
        problems = []
        for name in TrackedFiles.names("*.js", "*.mjs"):
            text = ScriptScopeTest.rendered((Repository.ROOT / name).read_text(encoding="utf-8"))
            problems += [f'{name} holds the statement "{statement}" at its top level.' for statement in ScriptScope.problems(text)]
        for name in TrackedFiles.names("*.html"):
            for script in ScriptScope.inline_scripts((Repository.ROOT / name).read_text(encoding="utf-8")):
                problems += [f'{name} holds the statement "{statement}" at the top level of a script.' for statement in ScriptScope.problems(script)]
        assert problems == []

    def test_no_web_module_imports_a_module_that_imports_it_back(self):
        names = TrackedFiles.names("*.js", "*.mjs")
        graph = {name: ScriptScope.imports(Repository.ROOT, name, (Repository.ROOT / name).read_text(encoding="utf-8")) for name in names}
        assert [" imports ".join(cycle) for cycle in ScriptScope.cycles(graph)] == []

    def test_the_import_scan_finds_a_cycle_through_files_and_plugins(self, tmp_path: Path):
        for plugin in ("first", "second"):
            (tmp_path / "plugins" / plugin / "web").mkdir(parents=True)
            manifest = {"id": plugin, "parts": {"web": {"module": f"web/{plugin}.js"}}}
            (tmp_path / "plugins" / plugin / "plugin.json").write_text(json.dumps(manifest), encoding="utf-8")
        sources = {
            "plugins/first/web/first.js": 'import { Shared } from "./shared.js";\nimport { Second } from "haylen-plugin:second";\n',
            "plugins/first/web/shared.js": "export class Shared {}\n",
            "plugins/second/web/second.js": 'import { First } from "haylen-plugin:first";\n',
        }
        graph = {name: ScriptScope.imports(tmp_path, name, text) for name, text in sources.items()}
        assert graph["plugins/first/web/first.js"] == ["plugins/first/web/shared.js", "plugins/second/web/second.js"]
        assert ScriptScope.cycles(graph) == [["plugins/first/web/first.js", "plugins/second/web/second.js", "plugins/first/web/first.js"]]

    def test_the_engine_side_writes_nothing_of_the_object_of_the_page(self):
        text = ScriptScope.stripped(ScriptScopeTest.RUNTIME.read_text(encoding="utf-8"))
        assert ScriptScopeTest.WRITES_PAGE_OBJECT.findall(text) == []

    def test_the_page_side_writes_the_api_of_the_page_in_one_place(self):
        text = ScriptScope.stripped(ScriptScopeTest.PAGE.read_text(encoding="utf-8"))
        written = sorted(set(re.findall(r"\bhaylen\.(\w+) =[^=]", text)))
        assert written == ["createPluginContext", "editor", "emit", "nativePlugins", "openLink", "register", "unregister"]
        assert ScriptScopeTest.WRITES_PAGE_OBJECT.findall(text) == []

    def test_the_scan_finds_what_the_rules_forbid(self):
        source = """
            // A comment that names function helper() {} does not count.
            import { Other } from "./other.js";
            const language = "JavaScript";
            let count = 0;
            function helper() {}
            (function () {})();
            export const describe = (text) => text;
            export function load(context) {}
            class Plugin {
                static pattern = /"[^"]*"/;
                static load(context) { return { text: "}" }; }
            }
            export class Shared {}
            export default class SharedPlugin { start(context) {} }
            export default function load(context) { return Plugin.load(context); }
            HaylenRuntime.install(Module);
            await Check.run(process.argv.slice(2));
            self.onmessage = (event) => HaylenWorker.receive(event);
            registerProcessor("haylen-audio", HaylenAudioProcessor);
            var Module = { canvas: null };
            new HaylenSplash(document).follow(Module.haylen);
        """
        assert ScriptScope.problems(source) == [
            'const language = ""',
            "let count = 0",
            "function helper() {}",
            "(function () {})()",
            "export const describe =",
            "export function load(context) {}",
            "export default function load(context)",
        ]
