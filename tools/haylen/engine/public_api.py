import json
import re
from collections.abc import Iterable, Mapping
from pathlib import Path
from typing import ClassVar

from haylen.contract.contract_description import ContractDescription
from haylen.core.errors.changed_api_error import ChangedApiError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.engine.api_fact import ApiFact
from haylen.engine.api_list import ApiList
from haylen.engine.contract_api import ContractApi
from haylen.engine.cpp_api import CppApi
from haylen.engine.reference_api import ReferenceApi
from haylen.engine.schema_api import SchemaApi


class PublicApi:
    """Keeps the public API that apps and plugins rely on: records it as the list in `engine/api/` and checks that nothing of the list went away or changed and that nothing new demands more from a caller. What is new passes. The API of 3D and of XR, which still grows, stays out."""

    FOLDER = "engine/api"
    CONTRACT = "contract.txt"
    # The contexts of the contract whose names may still change.
    OPEN_CONTEXTS: ClassVar[frozenset[str]] = frozenset({"gltf", "xr"})
    OPEN_SUFFIX = "3d"
    # The headers of 3D and of XR, of the parts of plugins in Objective-C and of ports, whose contract has a version of its own.
    OPEN_HEADERS = re.compile(r"/(3d|xr|port)/|/platform/apple/")
    # The manifests by the name of their schema, each with the file of the list and the keys at its top that belong to 3D and to XR.
    MANIFESTS: ClassVar[dict[str, tuple[str, frozenset[str]]]] = {
        "haylen": ("haylen-json.txt", frozenset({"graphics3d", "physics3d", "navigation3d", "models", "xr"})),
        "plugin": ("plugin-json.txt", frozenset()),
    }

    def __init__(self, context: ToolingContext, root: Path, commands: Iterable[ApiFact]) -> None:
        """The API of the repository at `root` with the facts of its command line, which the command line hands over."""
        self.context = context
        self.root = root
        self.files = {**PublicApi.collect(root, commands), **self.headers(root)}
        self.folder = root / PublicApi.FOLDER

    def headers(self, root: Path) -> dict[str, list[ApiFact]]:
        """The facts of the C++ headers, a file for each context."""
        return {f"cpp/{context.replace('/', '-')}.txt": facts for context, facts in CppApi(self.context, root, PublicApi.OPEN_HEADERS).facts().items()}

    @staticmethod
    def collect(root: Path, commands: Iterable[ApiFact]) -> dict[str, list[ApiFact]]:
        description = ContractDescription.load(root / "engine" / "contract", "engine/contract")
        contexts = {document["context"] for _, document in description.contexts}
        frozen = frozenset(name for name in contexts - PublicApi.OPEN_CONTEXTS if not name.endswith(PublicApi.OPEN_SUFFIX))
        files = {PublicApi.CONTRACT: list(ContractApi.facts(description, frozen)), "commands.txt": list(commands)}
        schemas = {path.name: json.loads(path.read_text(encoding="utf-8")) for path in (root / "tools" / "haylen" / "schemas").glob("*.json")}
        for name, (file, left_out) in PublicApi.MANIFESTS.items():
            files[file] = list(SchemaApi(f"{name}.json", f"{name}.schema.json", schemas, left_out).facts())
        for page in sorted((root / "docs" / "lua-api").glob("*.md")):
            facts = list(ReferenceApi(page.read_text(encoding="utf-8")).facts())
            if facts and page.stem not in PublicApi.OPEN_CONTEXTS and not page.stem.endswith(PublicApi.OPEN_SUFFIX):
                files[f"lua/{page.stem}.txt"] = facts
        return files

    def record(self) -> dict[str, object]:
        """Adds what is new to the list and takes out what `except.txt` names, after the check that nothing else went away."""
        recorded = ApiList.read(self.folder)
        self.require(recorded)
        written = ApiList.write(self.folder, {name: [fact.text for fact in facts] for name, facts in self.files.items()})
        added = recorded.unrecorded(self.current())
        self.context.terminal.success(f"The list of the public API holds {len(self.current())} facts, {len(added)} of them new.")
        return {"facts": len(self.current()), "added": added, "written": written}

    def check(self, *, whole: bool, since: str | None) -> dict[str, object]:
        """Checks the API against the list, with `whole` also that the list holds everything, and with `since` that the list itself lost nothing after that commit."""
        recorded = ApiList.read(self.folder)
        self.require(recorded)
        if since is not None:
            earlier = ApiList.of(self.texts_at(since))
            lost = sorted(earlier.facts() - recorded.facts() - recorded.exceptions)
            lost = [fact for fact in lost if not fact.endswith(f" {ApiFact.REQUIRED}")]
            if lost:
                raise ChangedApiError(PublicApi.sentence(f'The list in `{PublicApi.FOLDER}` lost facts after "{since}"', lost))
        added = recorded.unrecorded(self.current())
        if whole and added:
            raise ChangedApiError(PublicApi.sentence('The list of the public API lacks what is new. Run "haylen engine api" to record it', added))
        note = f' Run "haylen engine api" to record the {len(added)} new ones.' if added else ""
        self.context.terminal.success(f"The public API keeps the {len(recorded.facts())} facts of its list.{note}")
        return {"facts": len(recorded.facts()), "unrecorded": added}

    def require(self, recorded: ApiList) -> None:
        gone = recorded.gone(self.current())
        if gone:
            raise ChangedApiError(PublicApi.sentence("The public API lost or changed what apps and plugins use", gone))
        demanded = recorded.demanded(fact for facts in self.files.values() for fact in facts)
        if demanded:
            raise ChangedApiError(PublicApi.sentence("The public API demands what it did not demand before, so apps and plugins that leave it out break", demanded))

    def current(self) -> frozenset[str]:
        return frozenset(fact.text for facts in self.files.values() for fact in facts)

    def texts_at(self, commit: str) -> Mapping[str, str]:
        """The files of the list at a commit of git, which holds none before the list began."""
        prefix = f"{PublicApi.FOLDER}/"
        git = ["git", "-C", str(self.root)]
        names = self.context.process.capture([*git, "ls-tree", "-r", "--name-only", commit, "--", prefix]).splitlines()
        return {name.removeprefix(prefix): self.context.process.capture([*git, "show", f"{commit}:{name}"]) for name in names}

    @staticmethod
    def sentence(problem: str, facts: list[str]) -> str:
        lines = "\n".join(f"  {fact}" for fact in facts)
        return f"{problem}:\n{lines}\nBring it back and add the new form beside it, as `docs/tools/api-policy.md` describes. What has to go by the word of the owner stands in `{PublicApi.FOLDER}/{ApiList.EXCEPTIONS}` with its reason."

    @staticmethod
    def repository(context: ToolingContext, commands: Iterable[ApiFact]) -> PublicApi:
        return PublicApi(context, Repository.ROOT, commands)
