import json
import sys


class PlayerProduct:
    """Writes the paths of the product that `haylen --json app build --target player` reports on its input as the outputs of a step."""

    @staticmethod
    def main() -> None:
        # A line of Windows would leave its carriage return at the end of each path.
        sys.stdout.reconfigure(newline="\n")
        product = json.load(sys.stdin)["result"]["product"]
        player, native, plugins = product["auxiliary"]
        for name, path in (("player", player), ("native", native), ("plugins", plugins), ("package", product["path"])):
            print(f"{name}={path}")


if __name__ == "__main__":
    PlayerProduct.main()
