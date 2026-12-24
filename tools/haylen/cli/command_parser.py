import argparse
import re
from typing import ClassVar, NoReturn

from haylen.core.errors.invalid_option_error import InvalidOptionError


class CommandParser(argparse.ArgumentParser):
    """The parser of a command, which answers a command line that it does not take with a sentence that says what is wrong and names the help of the command, as every other failure of the tooling does, instead of its usage."""

    # What argparse says of a command line that it refuses, each with the sentence that says it to a person.
    REFUSALS: ClassVar[tuple[tuple[str, str], ...]] = (
        (r"the following arguments are required: (?:command|action)", 'The command "{prog}" needs the name of one of its commands.'),
        (r"the following arguments are required: (?P<names>.+)", 'The command "{prog}" needs {names}.'),
        (r"argument (?:command|action(?:_\d+)?): invalid choice: '?(?P<value>.*?)'? \(choose from (?P<choices>.+)\)", 'There is no command "{prog} {value}". The commands are {choices}.'),
        (r"argument (?P<name>.+?): invalid choice: '?(?P<value>.*?)'? \(choose from (?P<choices>.+)\)", 'The value "{value}" is none that {name} takes. Use {choices}.'),
        (r"argument (?P<name>.+?): invalid int value: '(?P<value>.*)'", 'The value "{value}" of {name} is no whole number.'),
        (r"argument (?P<name>.+?): invalid float value: '(?P<value>.*)'", 'The value "{value}" of {name} is no number.'),
        (r"argument (?P<name>.+?): expected (?:one|at least one) argument", "The option {name} needs a value after it."),
        (r"argument (?P<name>.+?): expected (?P<count>\d+) arguments", "The option {name} needs {count} values after it."),
        (r"argument (?P<name>.+?): not allowed with argument (?P<other>.+)", "The option {name} does not go with {other}. Give one of them."),
        (r"one of the arguments (?P<names>.+) is required", 'The command "{prog}" needs one of {names}.'),
        (r"unrecognized arguments: (?P<extra>.+)", 'The command "{prog}" does not take "{extra}".'),
        (r'argument (?P<name>.+?): The value "(?P<value>.*?)" (?P<reason>.+)', 'The value "{value}" of {name} {reason}'),
    )

    def error(self, message: str) -> NoReturn:
        raise InvalidOptionError(f'{CommandParser.sentence(self.prog, message)} Run "{self.prog} --help" to see what it takes.')

    @staticmethod
    def sentence(program: str, message: str) -> str:
        """The sentence that says a refusal of argparse to a person. A refusal that is a sentence already stays as it is."""
        for pattern, sentence in CommandParser.REFUSALS:
            found = re.fullmatch(pattern, message, re.DOTALL)
            if found is None:
                continue
            words = found.groupdict()
            for key in ("name", "other"):
                if key in words:
                    words[key] = f'"{words[key].split("/")[0]}"'
            if "names" in words:
                words["names"] = CommandParser.listed(re.split(r", | ", words["names"]), "and" if "one of" not in sentence else "or")
            if "choices" in words:
                words["choices"] = CommandParser.listed([choice.strip("'") for choice in words["choices"].split(", ")], "or" if "Use" in sentence else "and")
            return sentence.format(prog=program, **words)
        return message

    @staticmethod
    def listed(words: list[str], conjunction: str) -> str:
        quoted = [f'"{word.split("/")[0]}"' for word in words]
        return quoted[0] if len(quoted) == 1 else f"{', '.join(quoted[:-1])} {conjunction} {quoted[-1]}"
