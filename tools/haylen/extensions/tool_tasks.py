import json
from collections.abc import Mapping, Sequence

from haylen.contract.contract_description import ContractDescription
from haylen.contract.tool_protocol import ToolProtocol
from haylen.core.errors.build_error import BuildError
from haylen.core.frozen import Frozen
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.extensions.tool_extension import ToolExtension
from haylen.model.app_manifest import AppManifest
from haylen.model.configuration import Configuration


class ToolTasks:
    """Runs one task of a tool extension through the protocol of tool extensions: starts its process in the folder of the app, writes the `start` of the task with the values of the plugin and the secrets that the environment holds, prints what the extension logs and returns the result of the task once the result and every message passed the schemas of the protocol. A secret never reaches the terminal or the log of the command, since every line of the extension that holds one shows it masked, also the result of a command and of a report, which the command shows."""

    MASK = "******"
    # The kinds whose result the command shows.
    SHOWN = frozenset({"command", "report"})
    # The shortest line of a secret of several lines, such as a private key, that is masked on its own, so the brackets of a secret that holds JSON never mask the text of the extension.
    LINE = 8

    def __init__(self, context: ToolingContext, protocol: ToolProtocol | None = None) -> None:
        self.context = context
        self.protocol = protocol or ToolProtocol.engine()

    def run(self, extension: ToolExtension, kind: str, request: Mapping[str, object], *, app: AppManifest, target: str | None, configuration: Configuration | None) -> Mapping[str, object]:
        secrets = self.secrets(extension)
        start = {
            "message": "start",
            "contract": ContractDescription.recorded_version(Repository.ENGINE / "contract"),
            "kind": kind,
            "name": extension.name,
            "plugin": {"id": extension.plugin.id, "version": extension.plugin.manifest.version.text, "folder": str(extension.plugin.folder)},
            "app": {"folder": str(app.folder), "name": app.name, "identifier": app.identifier},
            "target": target,
            "configuration": configuration.value if configuration is not None else None,
            "parameters": Frozen.thaw(extension.plugin.parameters),
            "secrets": secrets,
            "request": dict(request),
        }
        masks = ToolTasks.masks(secrets)
        ended: dict[str, object] = {}
        code = self.context.process.exchange(
            extension.command(),
            json.dumps(start),
            lambda line: self.answer(extension, line, masks, ended),
            title=extension.title,
            cwd=app.folder,
            env=dict(self.context.environment),
            seconds=extension.seconds,
            last=json.dumps({"message": "cancel"}),
            scrub=lambda text: ToolTasks.masked(text, masks),
        )
        ending = f"was stopped by the signal {-code}" if code < 0 else f"ended with exit code {code}"
        if not ended:
            raise BuildError(f"{extension.title} {ending} before it wrote a result or a failure. The log of the command holds what it wrote on its error output.")
        if "failure" in ended:
            raise BuildError(f"{extension.title} failed: {ended['failure']}")
        if code != 0:
            raise BuildError(f"{extension.title} wrote its result and then {ending}, so the task may not be done. The log of the command holds what it wrote on its error output.")
        result = ended["result"]
        problems = self.protocol.validator("result", kind).problems(result)
        if problems:
            raise BuildError(f"{extension.title} wrote a result that the protocol of tool extensions refuses: {ToolTasks.masked(' '.join(problems), masks)} Fix the extension.")
        return json.loads(ToolTasks.masked(json.dumps(result), masks)) if kind in ToolTasks.SHOWN else result

    def secrets(self, extension: ToolExtension) -> dict[str, str]:
        """The values of the secret parameters of the plugin that the environment holds, which fails for a required one that it lacks."""
        found = {}
        for name, parameter in extension.plugin.manifest.parameters.items():
            if not parameter.secret:
                continue
            value = parameter.secret_value(extension.plugin.id, extension.plugin.reference.parameters, self.context.environment)
            if value is not None:
                found[name] = value
        return found

    def answer(self, extension: ToolExtension, line: str, masks: Sequence[str], ended: dict[str, object]) -> bool:
        """Takes one line of the extension and tells whether the task ended."""
        text = ToolTasks.masked(line.strip(), masks)
        if not text:
            return False
        try:
            # Python reads `NaN` and `Infinity`, which JSON does not have, so they count as no value.
            message = json.loads(line, parse_constant=lambda name: None)
        except ValueError, RecursionError:
            raise BuildError(
                f"{extension.title} wrote a line that is no JSON object of the protocol of tool extensions. Write only messages on the output, and anything else on the error output.", details=text
            ) from None
        name = message.get("message") if isinstance(message, dict) else None
        if not isinstance(name, str) or name not in self.protocol.messages or self.protocol.messages[name]["from"] != "extension":
            raise BuildError(f'{extension.title} wrote a line that is no message of an extension, such as "log" or "result".', details=text)
        problems = self.protocol.validator("message", name).problems(message)
        if problems:
            raise BuildError(f'{extension.title} wrote the message "{name}" that the protocol of tool extensions refuses: {ToolTasks.masked(" ".join(problems), masks)}', details=text)
        if name == "log" and message["level"] == "info":
            self.context.terminal.info(ToolTasks.masked(message["text"], masks))
        elif name == "log" and message["level"] == "warning":
            self.context.terminal.warning(ToolTasks.masked(message["text"], masks))
        elif name == "log":
            self.context.terminal.error(ToolTasks.masked(message["text"], masks))
        elif name == "progress":
            self.context.terminal.progress(ToolTasks.masked(message.get("text", f"{round(message['fraction'] * 100)}%"), masks))
        elif name == "result":
            ended["result"] = message["result"]
        else:
            ended["failure"] = ToolTasks.masked(message["text"], masks)
        return bool(ended)

    @staticmethod
    def masks(secrets: Mapping[str, str]) -> tuple[str, ...]:
        """The texts that show a secret, the longest first: each value, the lines of a value of several lines, which an extension writes one by one, and the forms of both in JSON."""
        found = set()
        for value in secrets.values():
            lines = [line.strip() for line in value.splitlines()]
            for text in (value, *(line for line in lines if len(line) >= ToolTasks.LINE)):
                found |= {text, json.dumps(text)[1:-1], json.dumps(text, ensure_ascii=False)[1:-1]}
        return tuple(sorted(found, key=len, reverse=True))

    @staticmethod
    def masked(text: str, masks: Sequence[str]) -> str:
        for shown in masks:
            text = text.replace(shown, ToolTasks.MASK)
        return text
