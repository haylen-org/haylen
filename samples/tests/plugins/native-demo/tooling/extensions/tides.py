import json
import pathlib
import sys


class Tides:
    """The command of Native Demo that `haylen plugin run` starts, which reads the tides of the content of the plugin, logs each one and answers the highest tide as its result, or fails with a sentence when the file is damaged."""

    FILE = pathlib.Path("content") / "tides.json"

    @staticmethod
    def main() -> None:
        start = json.loads(sys.stdin.readline())
        path = pathlib.Path(start["plugin"]["folder"]) / Tides.FILE
        tides = Tides.read(path)
        if not tides:
            Tides.send({"message": "failure", "text": f"The file `{path}` of Native Demo does not hold a list of tides. Take the file again from the plugin."})
            return

        for tide in tides:
            Tides.send({"message": "log", "level": "info", "text": f"A {tide['kind']} tide of {tide['height']} meters at {tide['time']}."})
        highest = max(tides, key=lambda tide: tide["height"])
        Tides.send({"message": "result", "result": {"highest": highest}})

    @staticmethod
    def read(path: pathlib.Path) -> list[dict[str, object]]:
        """The tides of the file, or an empty list when the file is missing or damaged."""
        if not path.is_file():
            return []
        try:
            document = json.loads(path.read_text(encoding="utf-8"))
        except ValueError:
            return []
        tides = document.get("tides") if isinstance(document, dict) else None
        return tides if isinstance(tides, list) else []

    @staticmethod
    def send(message: dict[str, object]) -> None:
        print(json.dumps(message), flush=True)


if __name__ == "__main__":
    Tides.main()
