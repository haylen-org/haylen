from collections.abc import Iterable, Mapping
from pathlib import Path

from haylen.core.errors.changed_api_error import ChangedApiError
from haylen.engine.api_fact import ApiFact


class ApiList:
    """The recorded list of the public API in `engine/api/`: a text file for each part, sorted, with one fact in each line, and `except.txt` with the facts that may go, each with its reason after a tab."""

    EXCEPTIONS = "except.txt"
    SUFFIX = ".txt"

    def __init__(self, files: Mapping[str, frozenset[str]], exceptions: frozenset[str]) -> None:
        self.files = dict(files)
        self.exceptions = exceptions

    @staticmethod
    def read(folder: Path) -> ApiList:
        texts = {path.relative_to(folder).as_posix(): path.read_text(encoding="utf-8") for path in sorted(folder.rglob(f"*{ApiList.SUFFIX}"))}
        return ApiList.of(texts)

    @staticmethod
    def of(texts: Mapping[str, str]) -> ApiList:
        """The list that the texts of its files hold, by their paths in the folder of the list."""
        files = {name: frozenset(text.splitlines()) for name, text in texts.items() if name != ApiList.EXCEPTIONS}
        return ApiList(files, ApiList.exceptions_of(texts.get(ApiList.EXCEPTIONS, "")))

    @staticmethod
    def exceptions_of(text: str) -> frozenset[str]:
        exceptions = set()
        for number, line in enumerate(text.splitlines(), start=1):
            fact, _, reason = line.partition("\t")
            if not reason.strip():
                raise ChangedApiError(f"Line {number} of `engine/api/{ApiList.EXCEPTIONS}` gives no reason. Write the line of the list that may go, a tab and the reason.")
            exceptions.add(fact)
        return frozenset(exceptions)

    def facts(self) -> frozenset[str]:
        return frozenset().union(*self.files.values())

    def gone(self, current: frozenset[str]) -> list[str]:
        """The facts of the list that the API no longer holds and that no exception names. A fact that callers had to meet may go, since nobody who met it breaks."""
        required = f" {ApiFact.REQUIRED}"
        return sorted(fact for fact in self.facts() - current - self.exceptions if not fact.endswith(required))

    def demanded(self, facts: Iterable[ApiFact]) -> list[str]:
        """The facts that callers have to meet now while what they belong to was in the list without them."""
        known = self.facts()
        return sorted(fact.text for fact in facts if fact.is_required and fact.text not in known and fact.parent in known)

    def unrecorded(self, current: frozenset[str]) -> list[str]:
        return sorted(current - self.facts())

    @staticmethod
    def write(folder: Path, files: Mapping[str, Iterable[str]]) -> list[str]:
        """Writes the files whose facts changed and returns their names."""
        written = []
        for name, facts in sorted(files.items()):
            path = folder / name
            text = "".join(f"{fact}\n" for fact in sorted(set(facts)))
            if path.is_file() and path.read_text(encoding="utf-8") == text:
                continue
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8", newline="\n")
            written.append(name)
        return written
