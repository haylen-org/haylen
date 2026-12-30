# 🧩 Tool extensions

This guide explains tool extensions: programs of a plugin that the command `haylen` runs while it prepares, builds, packages and publishes an app. An extension adds a step to the tooling, such as an importer of a map format, a signer that keeps its key on a server or a command of the plugin, without a change to Haylen. An extension is a Python module or a prebuilt executable of any language, and it talks with the tooling through one JSON object per line.

## Declare an extension

A plugin declares each extension in a `toolExtension` [contribution](../reference/plugin-json.md#types-of-the-core) of its `plugin.json`. The contribution names the extension, the kinds of tasks that it runs and how it starts.

```json
{
    "contributions": [
        {
            "type": "toolExtension",
            "platforms": ["ios", "android", "web", "windows", "macos", "linux"],
            "name": "maps",
            "kinds": ["importer", "command"],
            "files": [".tmx"],
            "commands": ["mapsCheck"],
            "python": {"module": "maps_tools.extension"}
        }
    ]
}
```

| Field | Value |
| --- | --- |
| `name` | The name of the extension in camelCase, which no other extension of the app takes. |
| `kinds` | The [kinds](#kinds) of tasks that the extension runs. |
| `python` | The `module` that uv runs with the Python and the lock of the folder `tooling` of the plugin. |
| `executables` | The prebuilt executable for each machine, by `windows-x64`, `linux-x64`, `linux-arm64`, `macos-arm64` and `macos-x64`, relative to the plugin folder. An extension has `python` or `executables`. |
| `files` | The suffixes of the files that an importer, a compiler or an asset processor takes, such as `.tmx`. |
| `commands` | The commands that `haylen plugin run` starts. |
| `formats` | The package formats that a package step or a signer works on, every format without them, or the formats that a package format adds. |
| `seconds` | The longest time that one task takes from the start of the process, 600 by default, after which the tooling stops the extension with every process that it started. |

A Python extension lives in the folder `tooling` of the plugin, with its `pyproject.toml` and the `uv.lock` that the command `uv lock` writes, so every machine runs it with the same packages. The plugin that [`haylen plugin new`](../reference/commands.md#plugin-new) writes starts with one, the package `extensions` of its folder `tooling`, whose module `extensions.echo` is a command named after the id of the plugin in camelCase with `Echo` after it, such as `cameraScannerEcho`, which answers its arguments. A closed extension ships one executable for each machine that it runs on, and the tooling stops with the machines it has on any other.

## The protocol

The tooling starts the extension in the folder of the app for one task and writes the message `start` on its standard input. The extension writes any number of `log` and `progress` messages on its standard output and ends with one `result` or one `failure`, and then its process exits, with the status 0 after a `result`. The first of the two ends the task, so the tooling reads nothing after it, and a process that exits with another status after its `result` fails the task. Everything that the extension writes on its standard error goes to the log of the command in `build/logs`. When the command stops early, the extension receives `cancel` and has a few seconds to end. The extension runs in a session of its own, so Ctrl+C in the terminal reaches it only as that `cancel`, and every process that it started ends with it. The [reference of the contract](../reference/contract.md#the-protocol-of-tool-extensions) gives the JSON Schema of every message and of the request and the result of every kind, and the tooling refuses a message that breaks them.

| Message | From | What it carries |
| --- | --- | --- |
| `start` | The tooling | The version of the contract, the kind, the plugin with its folder, the app, the target and the configuration, `Debug` or `Release`, the values of the parameters of the plugin, its secrets and the `request` of the kind. |
| `cancel` | The tooling | Nothing. The extension stops its task and writes a `failure`. |
| `log` | The extension | A `level`, `info`, `warning` or `error`, and a `text` that the terminal shows. |
| `progress` | The extension | A `fraction` from 0 to 1 and an optional `text`. |
| `result` | The extension | The `result` of the kind. |
| `failure` | The extension | A `text` that says what happened and what to do, which becomes the error of the command. |

This Python module is a complete importer, which turns a `.tmx` map into a JSON file that the app loads.

```python
import json
import pathlib
import sys


class Extension:
    """Converts a map file into the JSON file of the same name that the app loads."""

    @staticmethod
    def main() -> None:
        start = json.loads(sys.stdin.readline())
        request = start["request"]
        source = pathlib.Path(request["source"])
        name = source.with_suffix(".json").name
        (pathlib.Path(request["output"]) / name).write_text(json.dumps({"map": source.read_text()}))
        print(json.dumps({"message": "log", "level": "info", "text": f"Converted {source.name}."}), flush=True)
        print(json.dumps({"message": "result", "result": {"files": [name]}}), flush=True)


if __name__ == "__main__":
    Extension.main()
```

## Kinds

Each kind runs at one step of the pipeline of an app, for the target and the configuration of the command, in the order of the plugins of `haylen.json`.

| Kind | When it runs | What it does |
| --- | --- | --- |
| `command` | `haylen plugin run <name>` | Runs a command of the plugin with the words after `--`. |
| `importer` | Every preparation and every save in a development run | Converts a file of a format that the engine does not read into assets, which the package carries in place of the file. |
| `compiler` | Every preparation and every save in a development run | Compiles a source file into the files that the app loads, as an importer does. |
| `assetProcessor` | Every preparation and every save in a development run | Processes an asset of the package, such as one it compresses, which the package carries in place of the asset. |
| `preparationStep` | Every preparation whose inputs changed | Changes the generated project, before the `afterPrepare` scripts of the app. |
| `buildStep` | Every build | Works on the built product before the build verifies it, such as one that puts a library that the engine part of the plugin opens into the folder `libraries`, beside the executable of a Windows or Linux app or beside the engine parts that the desktop player loads. |
| `packageStep` | `haylen app package` | Works on the product before it is packaged, such as one that writes the catalog of the integrity of the files of the app. |
| `packageFormat` | `haylen app package --format <format>` | Packages the product in a format of the plugin. |
| `symbolProcessor` | Every Release build that verified | Receives the folder `symbols/` of the product, such as to upload it to a service of crash reports. |
| `contentPublisher` | `haylen content publish` | Publishes the publication tree that the command wrote, such as to a server of the plugin. |
| `signer` | `haylen app package` | Signs each package of the formats it names, after the package was written. |
| `report` | `haylen project inspect` | Reports facts of the app, such as the data that the plugin collects, its size or its licenses, which the command shows as a table. |

An importer, a compiler and an asset processor run on the files of `content` of the app and of every plugin whose suffix their `files` name. One extension alone takes a file: an importer that names its suffix comes before a compiler, and a compiler before an asset processor, and among the extensions of one kind the first one in the order of the plugins takes it. They write into the folder `processed` of the product, and the build folder of the app records what each file produced, so a file runs again only when it, its extension, the plugin or the target changed. What a task writes reaches the package only once the task ended with its `result`, and a file that converts into the path of another file of the package stops the preparation with both names. A preparation of the same inputs therefore runs no task and writes the same project.

## Package formats

An extension of the kind `packageFormat` writes into an empty folder, and the packages that its `result` names move into the output of the command once it ended, so a task that fails leaves the packages of an earlier run as they were. A `packageStep`, a `buildStep` and a `signer` work on the files in place. They run again after a task that failed in the middle, so they have to accept a product that they changed before.

A plugin that works only in some package formats, such as a store plugin whose purchases need the package of that store, names them in a `packageFormats` contribution. `haylen app package` then stops on any other format with the name of the format and the formats of the plugin.

```json
{"type": "packageFormats", "platforms": ["windows"], "formats": ["msix"]}
```

## Development environment

A plugin whose SDK reads a variable of the environment while the app is developed, such as the id of the app that the SDK of a store needs outside the client of the store, gives it in a `developmentEnvironment` contribution, one field for each variable, whose name holds capital letters, digits and underscores. The Debug runs of `haylen app run` hand the app those variables on every platform, and no generated project, package or Release build carries them. On this machine, in the player, in the server, on the Apple simulators and on Apple devices the process of the app starts with them. On Android they travel as the extra `dev.haylen.environment` of the intent, next to the address of the development server, and the activity of a debuggable app sets them in the environment of its process before the engine loads. On the web the site server answers them in the `config.json` of the run, never in a file of the site, and the runtime sets them in the environment of the module before its program starts, where `getenv` reads them. Two plugins that give one variable different values stop the preparation with both names.

```json
{"type": "developmentEnvironment", "platforms": ["android", "ios", "macos", "web", "windows", "linux"], "STORE_APP_ID": "${appId}"}
```

## Secret parameters

A parameter with `secret` set to `true` holds a secret, such as the token of a service that receives symbols. Its value comes only from an environment variable, which its `default` names as `$ENV{NAME}` and which an app replaces with a variable of its own in `haylen.json`, and it reaches the `secrets` of the `start` of the extensions of the plugin, and the engine part of the plugin only when its `engine` is `true`, as [the parameters of an engine part](../platform/plugins.md#the-parameters-of-an-engine-part) describe. It never reaches a package, the list of plugins of a product or the Lua API of the plugin: `haylen.json` names only the variable, a contribution cannot name it in a placeholder, and the terminal and the log of the command show it masked wherever the extension writes it, also in the result of a command or a report, and each line of a secret of several lines, such as a private key, on its own when it has at least 8 characters.

```json
{
    "parameters": {
        "uploadToken": {"type": "string", "description": "The token of the service of crash reports.", "secret": true, "required": true, "default": "$ENV{CRASHES_UPLOAD_TOKEN}"}
    }
}
```

A required secret that the environment lacks stops every task of the extensions of its plugin with the name of the variable.
