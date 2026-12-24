import json
from collections.abc import Mapping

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
    """Runs one task of a tool extension through the protocol of tool extensions: starts its process in the folder of the app, writes the `start` of the task with the values of the plugin and the secrets that the environment holds, prints what the extension logs and returns the result of the task once the result and every message passed the schemas of the protocol. A secret never reaches the terminal or the log of the command, since every line of the extension that holds one shows it masked."""

    MASK = "******"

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
            "configuration": configuration.value.lower() if configuration is not None else None,
            "parameters": Frozen.thaw(extension.plugin.parameters),
            "secrets": secrets,
            "request": dict(request),
        }
        ended: dict[str, object] = {}
        code = self.context.process.exchange(
            extension.command(),
            json.dumps(start),
            lambda line: self.answer(extension, line, secrets, ended),
            title=extension.title,
            cwd=app.folder,
            env=dict(self.context.environment),
            seconds=extension.seconds,
            last=json.dumps({"message": "cancel"}),
            scrub=lambda text: ToolTasks.masked(text, secrets),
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
            raise BuildError(f"{extension.title} wrote a result that the protocol of tool extensions refuses: {' '.join(problems)} Fix the extension.")
        return result

    def secrets(self, extension: ToolExtension) -> dict[str, str]:
        """The values of the secret parameters of the plugin that the environment holds, which fails for a required one that it lacks."""
        found = {}
        for name, parameter in extension.plugin.manifest.parameters.items():
            if not parameter.secret:
                continue
            value = parameter.secret_value(name, extension.plugin.id, self.context.environment)
            if value is not None:
                found[name] = value
        return found

    def answer(self, extension: ToolExtension, line: str, secrets: Mapping[str, str], ended: dict[str, object]) -> bool:
        """Takes one line of the extension and tells whether the task ended."""
        text = ToolTasks.masked(line.strip(), secrets)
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
            raise BuildError(f'{extension.title} wrote the message "{name}" that the protocol of tool extensions refuses: {" ".join(problems)}', details=text)
        if name == "log" and message["level"] == "info":
            self.context.terminal.info(ToolTasks.masked(message["text"], secrets))
        elif name == "log" and message["level"] == "warning":
            self.context.terminal.warning(ToolTasks.masked(message["text"], secrets))
        elif name == "log":
            self.context.terminal.error(ToolTasks.masked(message["text"], secrets))
        elif name == "progress":
            self.context.terminal.progress(ToolTasks.masked(message.get("text", f"{round(message['fraction'] * 100)}%"), secrets))
        elif name == "result":
            ended["result"] = message["result"]
        else:
            ended["failure"] = ToolTasks.masked(message["text"], secrets)
        return bool(ended)

    @staticmethod
    def masked(text: str, secrets: Mapping[str, str]) -> str:
        for value in secrets.values():
            text = text.replace(value, ToolTasks.MASK)
        return text
