import json
import sys


class Echo:
    """The command of the plugin that `haylen plugin run` starts, which logs a line and answers the arguments that follow its name as its result."""

    @staticmethod
    def main() -> None:
        start = json.loads(sys.stdin.readline())
        arguments = start["request"]["arguments"]
        plugin = start["plugin"]["id"]
        Echo.send({"message": "log", "level": "info", "text": f'The plugin "{plugin}" echoes {len(arguments)} arguments.'})
        Echo.send({"message": "result", "result": {"echoed": arguments}})

    @staticmethod
    def send(message: dict[str, object]) -> None:
        print(json.dumps(message), flush=True)


if __name__ == "__main__":
    Echo.main()
