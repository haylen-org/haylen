import re

from haylen.core.repository import Repository
from tests.support.engine_sources import EngineSources


class PageBridgeTest:
    """The engine side of the web runtime calls its page side by name, on the page as an object and in the Worker mode through the link of the worker, whose messages the bridge of the page runs by name too. A name that one side lacks ends the start of every page of that mode, and nothing else finds it before a linked runtime runs in a browser."""

    FOLDER = Repository.ENGINE / "platform" / "web"
    RUNTIME = "haylen-runtime.js"
    PAGE = "haylen-page.js"
    WORKER = "haylen-worker.js"
    SERVICES = "engine/src/runtime/web/Services.cpp"
    # The platform layer of the Worker mode, which calls the link alone.
    WORKER_LAYER = "engine/src/runtime/worker/"
    CLASS = re.compile(r"^class (\w+)\b.*?^\}", re.DOTALL | re.MULTILINE)
    BASE = re.compile(r"class \w+ extends (\w+)")
    MEMBER = re.compile(r"^    (?:static )?(?:async )?(?:get )?(\w+)\(|\bthis\.(\w+) = ", re.MULTILINE)
    PART = re.compile(r"\bthis\.(\w+) = [^;]*?\bnew (\w+)\(")
    # A call of the engine into the page, in C++ through the object that the module keeps and in the engine side through the field of the runtime.
    ENGINE_CALL = re.compile(r"\bhaylenRuntime\.page\.(\w+(?:\.\w+)?)")
    SCRIPT_CALL = re.compile(r"\b(?:runtime|this)\.page\.(\w+(?:\.\w+)?)")
    ALIAS = re.compile(r"const (\w+) = Module\.haylenRuntime\.page\.(\w+);")
    POSTED_CALL = re.compile(r'\bcallPage\("([\w.]+)"|\bpath: "([\w.]+)"')
    EXPORT = re.compile(r"\bEMSCRIPTEN_KEEPALIVE\s[^;{]*?\b(haylen_\w+)\(")
    EXPORT_CALL = re.compile(r'"(haylen_(?:web|worker)_\w+)"')
    MESSAGE = re.compile(r'\b(?:post|ask)\(\{ type: "(\w+)"')
    MESSAGE_CASE = re.compile(r'case "(\w+)":|message\.type !== "(\w+)"')
    STATE_READ = re.compile(r"\b(?:this|link)\.state\.(\w+)")
    # The object of the state, whose entries either name their value or spread another object.
    STATE_WRITE = re.compile(r"\bconst state = \{(.*?)\};|\bsetState\(\{(.*?)\}\)|\bpageState\(\) \{.*?return \{(.*?)\n        \};", re.DOTALL)
    STATE_KEY = re.compile(r"(\w+): ")

    @staticmethod
    def script(name: str) -> str:
        return (PageBridgeTest.FOLDER / name).read_text(encoding="utf-8")

    @staticmethod
    def classes(name: str) -> dict[str, str]:
        return {found.group(1): found.group(0) for found in PageBridgeTest.CLASS.finditer(PageBridgeTest.script(name))}

    @staticmethod
    def names(found: list[tuple[str, ...]]) -> set[str]:
        return {name for groups in found for name in groups if name}

    @staticmethod
    def members(classes: dict[str, str], owner: str) -> set[str]:
        """The members of a class with those of the class that it extends."""
        base = PageBridgeTest.BASE.match(classes[owner])
        inherited = PageBridgeTest.members(classes, base.group(1)) if base and base.group(1) in classes else set()
        return PageBridgeTest.names(PageBridgeTest.MEMBER.findall(classes[owner])) | inherited

    @staticmethod
    def lacks(classes: dict[str, str], owner: str, path: str) -> bool:
        """Whether no member of the class answers the path, such as `audio.open`, whose first name is a part that the class makes. A name behind a member that is no part, such as a field of a value, belongs to nobody here."""
        first, _, rest = path.partition(".")
        if first not in PageBridgeTest.members(classes, owner):
            return True
        part = dict(PageBridgeTest.PART.findall(classes[owner])).get(first)
        return bool(rest) and part in classes and PageBridgeTest.lacks(classes, part, rest)

    @staticmethod
    def engine_calls() -> set[tuple[str, str]]:
        """The calls of the C++ into the page, each with its file."""
        calls = set()
        for file, text in EngineSources.read().items():
            calls |= {(path, file) for path in PageBridgeTest.ENGINE_CALL.findall(text)}
            for alias, part in PageBridgeTest.ALIAS.findall(text):
                calls |= {(f"{part}.{name}", file) for name in re.findall(rf"\b{alias}\.(\w+)", text)}
        return calls

    @staticmethod
    def script_calls() -> set[tuple[str, bool]]:
        """The calls of the engine side into the page, each with whether the worker makes it too: a line that asks where the runtime runs makes the call after its colon on the page alone."""
        calls = set()
        for line in PageBridgeTest.script(PageBridgeTest.RUNTIME).splitlines():
            shared, _, page = line.partition(" : ") if "hostedInWorker ? " in line else (line, "", "")
            calls |= {(path, True) for path in PageBridgeTest.SCRIPT_CALL.findall(shared)}
            calls |= {(path, False) for path in PageBridgeTest.SCRIPT_CALL.findall(page)}
        return calls

    @staticmethod
    def page_folders() -> list[str]:
        """The folders of the C++ whose part the worker makes without its page, such as the one of XR, which browsers give pages alone."""
        body = EngineSources.read()[PageBridgeTest.SERVICES].split("void Services::provideInWorker(", 1)[1].split("\n}\n", 1)[0]
        return [f"engine/src/runtime/web/{part}/" for part in re.findall(r"make_shared<(\w+)::\w+>\(false\)", body)]

    def test_the_page_answers_every_call_of_the_engine(self):
        classes = PageBridgeTest.classes(PageBridgeTest.PAGE)
        calls = {(path, file) for path, file in PageBridgeTest.engine_calls() if not file.startswith(PageBridgeTest.WORKER_LAYER)}
        calls |= {(path, PageBridgeTest.RUNTIME) for path, _ in PageBridgeTest.script_calls()}
        missing = sorted(f'{file} calls "{path}", which "HaylenPage" of {PageBridgeTest.PAGE} lacks' for path, file in calls if PageBridgeTest.lacks(classes, "HaylenPage", path))
        assert missing == []

    def test_the_parts_of_the_page_use_the_members_that_the_page_has(self):
        classes = PageBridgeTest.classes(PageBridgeTest.PAGE)
        paths = set(PageBridgeTest.SCRIPT_CALL.findall(PageBridgeTest.script(PageBridgeTest.PAGE)))
        missing = sorted(f'{PageBridgeTest.PAGE} uses "{path}", which "HaylenPage" lacks' for path in paths if PageBridgeTest.lacks(classes, "HaylenPage", path))
        assert len(paths) > 50
        assert missing == []

    def test_the_link_of_the_worker_answers_every_call_that_a_worker_makes(self):
        classes = PageBridgeTest.classes(PageBridgeTest.RUNTIME)
        bridge = PageBridgeTest.classes(PageBridgeTest.PAGE)["HaylenWorkerBridge"]
        folders = tuple(PageBridgeTest.page_folders())
        # The page answers a request of the editor by itself where its bridge tells the method apart, so the function of that request never runs in a worker.
        answered = tuple(f"{method}." for method in re.findall(r'\bmethod !== "(\w+)"', bridge))
        calls = {(path, file) for path, file in PageBridgeTest.engine_calls() if not file.startswith(folders)}
        calls |= {(path, PageBridgeTest.RUNTIME) for path, shared in PageBridgeTest.script_calls() if shared and not path.startswith(answered)}
        missing = sorted(f'{file} calls "{path}", which "HaylenPageLink" of {PageBridgeTest.RUNTIME} lacks' for path, file in calls if PageBridgeTest.lacks(classes, "HaylenPageLink", path))
        assert missing == []

    def test_each_side_of_the_bridge_knows_what_the_other_sends(self):
        page, runtime = PageBridgeTest.classes(PageBridgeTest.PAGE), PageBridgeTest.classes(PageBridgeTest.RUNTIME)
        scripts = {name: PageBridgeTest.script(name) for name in (PageBridgeTest.PAGE, PageBridgeTest.RUNTIME, PageBridgeTest.WORKER)}
        missing = [
            f'{PageBridgeTest.RUNTIME} posts the call "{path}", which "HaylenPage" of {PageBridgeTest.PAGE} lacks'
            for path in PageBridgeTest.names(PageBridgeTest.POSTED_CALL.findall(scripts[PageBridgeTest.RUNTIME]))
            if PageBridgeTest.lacks(page, "HaylenPage", path)
        ]

        exports = {name for text in EngineSources.read().values() for name in PageBridgeTest.EXPORT.findall(text)}
        missing += [
            f'{name} calls "{function}", which no export of engine/src/runtime answers' for name, text in scripts.items() for function in set(PageBridgeTest.EXPORT_CALL.findall(text)) - exports
        ]

        heard = PageBridgeTest.names(PageBridgeTest.MESSAGE_CASE.findall(runtime["HaylenPageLink"] + scripts[PageBridgeTest.WORKER]))
        missing += [f'{PageBridgeTest.PAGE} posts the message "{message}", which the worker does not know' for message in set(PageBridgeTest.MESSAGE.findall(scripts[PageBridgeTest.PAGE])) - heard]
        heard = PageBridgeTest.names(PageBridgeTest.MESSAGE_CASE.findall(page["HaylenWorkerBridge"]))
        missing += [
            f'{PageBridgeTest.RUNTIME} posts the message "{message}", which "HaylenWorkerBridge" of {PageBridgeTest.PAGE} does not know'
            for message in set(PageBridgeTest.MESSAGE.findall(runtime["HaylenPageLink"])) - heard
        ]

        given = {key for groups in PageBridgeTest.STATE_WRITE.findall(scripts[PageBridgeTest.PAGE]) for text in groups for key in PageBridgeTest.STATE_KEY.findall(text)}
        read = {key for name, text in runtime.items() if name.endswith("Link") for key in PageBridgeTest.STATE_READ.findall(text)}
        missing += [f'{PageBridgeTest.RUNTIME} reads "{key}" of the state of the page, which {PageBridgeTest.PAGE} never gives' for key in read - given]
        assert sorted(missing) == []
