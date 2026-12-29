import argparse
import json
from collections.abc import Iterator

from haylen.engine.api_fact import ApiFact


class CommandApi:
    """The facts of a command of the command line: its arguments by their places and its options, with the values and the default that each one takes."""

    @staticmethod
    def facts(words: tuple[str, ...], parser: argparse.ArgumentParser) -> Iterator[ApiFact]:
        command = ApiFact(f"haylen {' '.join(words)}")
        yield command
        place = 0
        for action in parser._actions:
            if not action.option_strings:
                place += 1
            names = action.option_strings or [f"argument {place} {action.dest}"]
            for name in names:
                yield from CommandApi.taken(command, name, action)

    @staticmethod
    def taken(command: ApiFact, name: str, action: argparse.Action) -> Iterator[ApiFact]:
        base = ApiFact(f"{command.text} {name}", command.text)
        yield base
        if action.required:
            yield base.needed()
        if action.option_strings:
            yield ApiFact(f"{base.text} {'switch' if action.nargs == 0 else 'value'}", base.text)
        for choice in action.choices or ():
            yield ApiFact(f"{base.text} takes {choice}", base.text)
        if action.default not in (None, False, argparse.SUPPRESS):
            yield ApiFact(f"{base.text} default {json.dumps(action.default, default=str)}", base.text)
