from collections.abc import Collection, Mapping
from types import MappingProxyType
from typing import ClassVar

from haylen.model.contribution_type import ContributionType
from haylen.model.merge_mode import MergeMode


class CoreContributions:
    """The contribution types that the core names, apart from the types of the backends, which take the name of their backend in front: the oldest system version that a plugin needs, which the core reads itself on every platform and which the minimum of the target follows unless the app sets one of its own, the URL scheme of the links that open the app and the types of the files that open it, which each backend that declares them registers with its system, the app of a watch that comes with the app and the second product that runs the engine with part of the content of the app, such as an App Clip, which each backend that declares them builds next to the app, the language runtime of a plugin, which the tooling reads itself on every platform, the binaries and files that a plugin puts into the product, which each backend that declares them places where its platform finds them, the oldest version of a tool of the build that a plugin needs, which each backend checks against the tools that build its apps, and the tool extensions, package formats, files of assets loaded at run time, roles of the system and development environment of a plugin, which the tooling reads itself on every platform."""

    MINIMUM_SYSTEM_VERSION = "minimumSystemVersion"
    URL_SCHEME = "urlScheme"
    FILE_TYPE = "fileType"
    COMPANION_APP = "companionApp"
    APP_VARIANT = "appVariant"
    PRODUCT_LIBRARY = "productLibrary"
    PRODUCT_FILE = "productFile"
    HELPER_EXECUTABLE = "helperExecutable"
    LAUNCHER = "launcher"
    LICENSE = "license"
    TOOLCHAIN_REQUIREMENT = "toolchainRequirement"
    TOOL_EXTENSION = "toolExtension"
    PACKAGE_FORMATS = "packageFormats"
    DEVELOPMENT_ENVIRONMENT = "developmentEnvironment"
    LANGUAGE_RUNTIME = "languageRuntime"
    ASSET_FORMAT = "assetFormat"
    SYSTEM_ROLE = "systemRole"
    SYSTEM_LIBRARY = "systemLibrary"
    NAMES = frozenset(
        {
            MINIMUM_SYSTEM_VERSION,
            URL_SCHEME,
            FILE_TYPE,
            COMPANION_APP,
            APP_VARIANT,
            PRODUCT_LIBRARY,
            PRODUCT_FILE,
            HELPER_EXECUTABLE,
            LAUNCHER,
            LICENSE,
            TOOLCHAIN_REQUIREMENT,
            TOOL_EXTENSION,
            PACKAGE_FORMATS,
            DEVELOPMENT_ENVIRONMENT,
            LANGUAGE_RUNTIME,
            ASSET_FORMAT,
            SYSTEM_ROLE,
            SYSTEM_LIBRARY,
        }
    )
    # The roles of the system that every plugin names alike. A plugin names another one with the id of a plugin in front, such as "camera-scanner.scanner".
    SYSTEM_ROLES = ("notificationCenter", "pushNotifications")
    # How much a plugin needs a library of the system unless it says so.
    SYSTEM_LIBRARY_NEED = "recommended"
    # How a language runtime runs the code of an app: compiled before the app ships, read as it runs, or compiled into machine code as it runs, which needs the capability `executableMemory`.
    LANGUAGE_MODES = ("aheadOfTime", "interpreted", "justInTime")
    # The machines that run the prebuilt executable of a tool extension, by system and architecture as `Host` names them.
    HOSTS: ClassVar[dict[str, tuple[str, str]]] = {
        "windows-x64": ("windows", "x86_64"),
        "linux-x64": ("linux", "x86_64"),
        "linux-arm64": ("linux", "arm64"),
        "macos-arm64": ("macos", "arm64"),
        "macos-x64": ("macos", "x86_64"),
    }
    # A path inside the plugin folder or the product, which never leads outside it.
    RELATIVE: ClassVar[dict[str, object]] = {"type": "string", "minLength": 1, "not": {"pattern": "^/|^[A-Za-z]:|\\\\|(^|/)\\.\\.(/|$)"}}
    NAME: ClassVar[dict[str, object]] = {"type": "string", "pattern": "^[A-Za-z0-9][A-Za-z0-9._+-]*$"}

    @staticmethod
    def minimum_system_version(platforms: frozenset[str]) -> ContributionType:
        schema = {
            "type": "object",
            "additionalProperties": False,
            "required": ["version"],
            "properties": {"version": {"type": "string", "pattern": "^\\d+(\\.\\d+){0,2}$"}},
        }
        return ContributionType(
            name=CoreContributions.MINIMUM_SYSTEM_VERSION,
            platforms=platforms,
            schema=MappingProxyType(schema),
            identity=(),
            merge=MergeMode.ACCUMULATE,
            description="The oldest version of the system that the plugin runs on.",
        )

    @staticmethod
    def url_scheme(platforms: frozenset[str], registration: str) -> ContributionType:
        """The URL scheme of the links that open the app, which a backend declares for its platforms with the way it registers the scheme with the system."""
        schema = {
            "type": "object",
            "additionalProperties": False,
            "required": ["scheme"],
            "properties": {"scheme": {"type": "string", "pattern": "^[A-Za-z][A-Za-z0-9+.-]*$", "description": 'A URL scheme as RFC 3986 spells one, such as "camera-scanner".'}},
        }
        return ContributionType(
            name=CoreContributions.URL_SCHEME,
            platforms=platforms,
            schema=MappingProxyType(schema),
            identity=("scheme",),
            merge=MergeMode.UNIQUE,
            description=f"A URL scheme whose links open the app, which {registration}.",
        )

    @staticmethod
    def file_type(platforms: frozenset[str], registration: str) -> ContributionType:
        """A type of file that opens the app, which a backend declares for its platforms with the way it registers the type with the system."""
        schema = {
            "type": "object",
            "additionalProperties": False,
            "required": ["identifier", "name", "extensions", "mimeTypes"],
            "properties": {
                "identifier": {
                    "type": "string",
                    "pattern": "^[A-Za-z0-9-]+(\\.[A-Za-z0-9-]+)+$",
                    "description": 'The identifier of the type in reverse domain order, such as "com.example.level", which Apple platforms name it by and Windows names the class of its files by.',
                },
                "name": {"type": "string", "minLength": 1, "description": 'The name of the type that people read, such as "Island level".'},
                "extensions": {
                    "type": "array",
                    "minItems": 1,
                    "uniqueItems": True,
                    "items": {"type": "string", "pattern": "^(\\.[A-Za-z0-9]+)+$"},
                    "description": 'The extensions of the files of the type with their dot, such as ".level".',
                },
                "mimeTypes": {
                    "type": "array",
                    "minItems": 1,
                    "uniqueItems": True,
                    "items": {"type": "string", "pattern": "^[a-z]+/[A-Za-z0-9][A-Za-z0-9.+-]*$"},
                    "description": 'The MIME types of the files of the type, such as "application/x-island-level", which Android and Linux match files by.',
                },
                "role": {"enum": ["viewer", "editor"], "description": 'Whether the app edits the files or only views them, "viewer" by default.'},
                "owned": {
                    "type": "boolean",
                    "description": "Whether the app owns the type and declares it to the system, instead of a type that the system or another app declares, false by default.",
                },
            },
        }
        return ContributionType(
            name=CoreContributions.FILE_TYPE,
            platforms=platforms,
            schema=MappingProxyType(schema),
            identity=("identifier",),
            merge=MergeMode.UNIQUE,
            description=f"A type of file that opens the app, which {registration}.",
        )

    @staticmethod
    def companion_app(platforms: frozenset[str], fields: Mapping[str, object], required: Collection[str], watch: str) -> ContributionType:
        """The app of a watch that comes with the app and runs without the engine, which a backend declares for its platforms with the fields that name its sources and `watch` names the system of the watch."""
        name = {"type": "string", "pattern": "^[A-Z][A-Za-z0-9]*$", "description": 'The name of the companion, letters and digits that start with a capital letter, such as "Watch".'}
        schema = {"type": "object", "additionalProperties": False, "required": ["name", *required], "properties": {"name": name, **fields}}
        return ContributionType(
            name=CoreContributions.COMPANION_APP,
            platforms=platforms,
            schema=MappingProxyType(schema),
            identity=(),
            merge=MergeMode.EXCLUSIVE,
            description=f"The app of {watch} that comes with the app, which runs without the engine.",
        )

    @staticmethod
    def app_variant(platforms: frozenset[str], fields: Mapping[str, object], required: Collection[str], variant: str) -> ContributionType:
        """The second product that runs the engine with part of the content of the app, which a backend declares for its platforms with the fields of its kind of product and `variant` names that kind. The field `content` lists the assets that the variant keeps."""
        path = {
            **CoreContributions.RELATIVE,
            "description": 'An asset path, relative to "content" or under the prefix "@<id>/" of the content of a plugin, which names a file or a folder, such as "ui" or "@ocean-kit/sounds".',
        }
        content = {"type": "array", "minItems": 1, "uniqueItems": True, "items": path, "description": "The files and folders of the content that the variant keeps."}
        schema = {"type": "object", "additionalProperties": False, "required": ["content", *required], "properties": {"content": content, **fields}}
        return ContributionType(
            name=CoreContributions.APP_VARIANT,
            platforms=platforms,
            schema=MappingProxyType(schema),
            identity=(),
            merge=MergeMode.EXCLUSIVE,
            description=f"{variant}, a second product that runs the engine with part of the content of the app.",
        )

    @staticmethod
    def toolchain_requirement(platforms: frozenset[str], tools: Mapping[str, str]) -> ContributionType:
        """The oldest version of a tool of the build that a plugin needs, where `tools` names each tool that the backend checks with what it is."""
        listed = ", ".join(f'"{name}" for {title}' for name, title in sorted(tools.items()))
        schema = {
            "type": "object",
            "additionalProperties": False,
            "required": ["tool", "version"],
            "properties": {
                "tool": {"enum": sorted(tools), "description": f"The tool: {listed}."},
                "version": {"type": "string", "pattern": "^\\d+(\\.\\d+){0,2}$", "description": 'The oldest version of the tool that the plugin builds with, such as "27.0".'},
            },
        }
        return ContributionType(
            name=CoreContributions.TOOLCHAIN_REQUIREMENT,
            platforms=platforms,
            schema=MappingProxyType(schema),
            identity=(),
            merge=MergeMode.ACCUMULATE,
            description="The oldest version of a tool of the build that the plugin needs, which the preparation checks against the tool that builds the app.",
        )

    @staticmethod
    def tool_extension(platforms: frozenset[str], kinds: Collection[str]) -> ContributionType:
        """A tool extension of the plugin, a process that the tooling runs for the tasks of `kinds` through the protocol of tool extensions."""
        name = {"type": "string", "pattern": "^[a-z][A-Za-z0-9]*$"}
        schema = {
            "type": "object",
            "additionalProperties": False,
            "required": ["name", "kinds"],
            "oneOf": [{"required": ["python"]}, {"required": ["executables"]}],
            "allOf": [
                {"if": {"properties": {"kinds": {"contains": {"const": "command"}}}}, "then": {"required": ["commands"]}},
                {"if": {"properties": {"kinds": {"contains": {"enum": ["importer", "compiler", "assetProcessor"]}}}}, "then": {"required": ["files"]}},
                {"if": {"properties": {"kinds": {"contains": {"const": "packageFormat"}}}}, "then": {"required": ["formats"]}},
            ],
            "properties": {
                "name": name | {"description": "The name of the extension, which no other extension of the app takes."},
                "kinds": {"type": "array", "minItems": 1, "uniqueItems": True, "items": {"enum": sorted(kinds)}, "description": "The kinds of tasks that the extension runs."},
                "python": {
                    "type": "object",
                    "additionalProperties": False,
                    "required": ["module"],
                    "properties": {
                        "module": {
                            "type": "string",
                            "pattern": "^[A-Za-z_][A-Za-z0-9_]*(\\.[A-Za-z_][A-Za-z0-9_]*)*$",
                            "description": "The module that uv runs with the Python and the lock of the folder `tooling` of the plugin.",
                        }
                    },
                },
                "executables": {
                    "type": "object",
                    "minProperties": 1,
                    "additionalProperties": False,
                    "properties": {host: CoreContributions.RELATIVE for host in CoreContributions.HOSTS},
                    "description": "The prebuilt executable for each machine that runs it, by `windows-x64`, `linux-x64`, `linux-arm64`, `macos-arm64` and `macos-x64`, relative to the plugin folder.",
                },
                "files": {
                    "type": "array",
                    "minItems": 1,
                    "uniqueItems": True,
                    "items": {"type": "string", "pattern": "^\\.[A-Za-z0-9]+(\\.[A-Za-z0-9]+)*$"},
                    "description": 'The suffixes of the files that an importer, a compiler or an asset processor takes, such as ".tmx".',
                },
                "commands": {"type": "array", "minItems": 1, "uniqueItems": True, "items": name, "description": "The commands that `haylen plugin run` starts."},
                "formats": {
                    "type": "array",
                    "minItems": 1,
                    "uniqueItems": True,
                    "items": name,
                    "description": "The package formats that a package step or a signer works on, every format without them, or that a package format adds.",
                },
                "seconds": {"type": "integer", "minimum": 1, "maximum": 86400, "description": "The longest time that one task of the extension takes, 600 by default."},
            },
        }
        return ContributionType(
            name=CoreContributions.TOOL_EXTENSION,
            platforms=platforms,
            schema=MappingProxyType(schema),
            identity=("name",),
            merge=MergeMode.UNIQUE,
            description="A tool extension of the plugin, which the tooling runs for the tasks of its kinds.",
        )

    @staticmethod
    def package_formats(platforms: frozenset[str]) -> ContributionType:
        """The package formats that a plugin works in, so `haylen app package` stops on any other format with both names."""
        schema = {
            "type": "object",
            "additionalProperties": False,
            "required": ["formats"],
            "properties": {"formats": {"type": "array", "minItems": 1, "uniqueItems": True, "items": {"type": "string", "pattern": "^[a-z][A-Za-z0-9]*$"}}},
        }
        return ContributionType(
            name=CoreContributions.PACKAGE_FORMATS,
            platforms=platforms,
            schema=MappingProxyType(schema),
            identity=(),
            merge=MergeMode.ACCUMULATE,
            description="The package formats that the plugin works in.",
        )

    @staticmethod
    def language_runtime(platforms: frozenset[str]) -> ContributionType:
        """The language runtime of a plugin, which runs the apps whose `kind` names its kind: the folder of the package that holds their sources, the suffixes of those sources, the entry that the runtime starts, the ways it runs the code of an app, and the tool extension that compiles the sources with the suffix of what it writes."""
        schema = {
            "type": "object",
            "additionalProperties": False,
            "required": ["kind", "folder", "extensions", "entry", "modes"],
            "dependentRequired": {"compiler": ["code"], "code": ["compiler"]},
            "properties": {
                "kind": {
                    "type": "string",
                    "pattern": "^[a-z][a-z0-9]*$",
                    "not": {"enum": ["lua", "cpp"]},
                    "description": 'The kind of the apps that the runtime runs, which the "kind" of their "haylen.json" names, such as "csharp".',
                },
                "folder": {
                    "type": "string",
                    "pattern": "^source(/[A-Za-z0-9_-][A-Za-z0-9._-]*)+$",
                    "description": 'The folder inside "source" of the app that holds the sources of an app of the kind, such as "source/scripts".',
                },
                "extensions": {
                    "type": "array",
                    "minItems": 1,
                    "uniqueItems": True,
                    "items": {"type": "string", "pattern": "^\\.[A-Za-z0-9]+$"},
                    "description": 'The suffixes of the sources of the language, such as ".cs", which a release never ships as text.',
                },
                "entry": {**CoreContributions.RELATIVE, "description": 'The package path of the file that the runtime starts, inside the folder, such as "source/scripts/main.cs".'},
                "modes": {
                    "type": "array",
                    "minItems": 1,
                    "uniqueItems": True,
                    "items": {"enum": list(CoreContributions.LANGUAGE_MODES)},
                    "description": 'How the runtime runs the code of an app: "aheadOfTime" compiled before the app ships, "interpreted" read as it runs and "justInTime" compiled into machine code as it runs.',
                },
                "compiler": {
                    "type": "string",
                    "pattern": "^[a-z][A-Za-z0-9]*$",
                    "description": 'The name of the "toolExtension" of the same plugin that compiles the sources of an app, whose kinds hold "compiler" and whose "files" hold every suffix of "extensions".',
                },
                "code": {
                    "type": "string",
                    "pattern": "^\\.[A-Za-z0-9]+$",
                    "description": 'The suffix of the files that the compiler writes in place of the sources, such as ".tinyc", which a protected release holds as compiled code.',
                },
            },
        }
        return ContributionType(
            name=CoreContributions.LANGUAGE_RUNTIME,
            platforms=platforms,
            schema=MappingProxyType(schema),
            identity=("kind",),
            merge=MergeMode.UNIQUE,
            description="The language runtime of the plugin, which runs the apps of its kind.",
        )

    @staticmethod
    def asset_format(platforms: frozenset[str]) -> ContributionType:
        """The files of assets that a plugin loads at run time, so the package carries them as they are and the tooling converts none of them, such as the models of a format that the plugin reads itself."""
        schema = {
            "type": "object",
            "additionalProperties": False,
            "required": ["files"],
            "properties": {
                "files": {
                    "type": "array",
                    "minItems": 1,
                    "uniqueItems": True,
                    "items": {"type": "string", "pattern": "^\\.[a-z0-9]+$"},
                    "description": 'The suffixes of the files in lowercase, such as ".fbx".',
                }
            },
        }
        return ContributionType(
            name=CoreContributions.ASSET_FORMAT,
            platforms=platforms,
            schema=MappingProxyType(schema),
            identity=(),
            merge=MergeMode.ACCUMULATE,
            description="The files of assets that the plugin loads at run time, which reach the package as they are.",
        )

    @staticmethod
    def system_role(platforms: frozenset[str]) -> ContributionType:
        """A part of the system that one plugin of an app serves, such as the delegate of the notification center or the push messages, so two plugins that take the same one stop the preparation instead of replacing each other while the app runs."""
        named = "|".join(CoreContributions.SYSTEM_ROLES)
        role = {
            "type": "string",
            "pattern": f"^({named}|[a-z][a-z0-9-]*(\\.[a-z][a-z0-9-]*)*\\.[a-z][A-Za-z0-9]*)$",
            "description": f'The role: {", ".join(CoreContributions.SYSTEM_ROLES)}, or a name in camelCase with the id of a plugin in front, such as "camera-scanner.scanner".',
        }
        schema = {"type": "object", "additionalProperties": False, "required": ["role"], "properties": {"role": role}}
        return ContributionType(
            name=CoreContributions.SYSTEM_ROLE,
            platforms=platforms,
            schema=MappingProxyType(schema),
            identity=("role",),
            merge=MergeMode.EXCLUSIVE,
            description="A part of the system that one plugin of an app serves.",
        )

    @staticmethod
    def system_library() -> ContributionType:
        """A library of Linux that a plugin opens while the app runs, or that a binary of the plugin links when it is required. The packages of the app ask the system for it, and the app builds without it."""
        package = r"[a-z0-9][a-z0-9+.-]+( \((<<|<=|=|>=|>>) [A-Za-z0-9.+~:-]+\))?"
        schema = {
            "type": "object",
            "additionalProperties": False,
            "required": ["name", "files", "debian"],
            "properties": {
                "name": {**CoreContributions.NAME, "description": 'The name of the library, which the plugins that share it give alike, such as "alsa".'},
                "files": {
                    "type": "array",
                    "minItems": 1,
                    "uniqueItems": True,
                    "items": {"type": "string", "pattern": r"^[A-Za-z0-9][A-Za-z0-9._+-]*\.so(\.[0-9]+)*$"},
                    "description": 'The files that serve the plugin, any one of them, the first one preferred, such as "libasound.so.2".',
                },
                "need": {
                    "enum": ["required", "recommended", "suggested"],
                    "default": CoreContributions.SYSTEM_LIBRARY_NEED,
                    "description": 'How much the plugin needs the library: "required" when the app does not start without it, "recommended", the default, when a feature of the plugin does not work without it, or "suggested" when it only adds to one.',
                },
                "debian": {
                    "type": "string",
                    "pattern": f"^{package}( \\| {package})*$",
                    "description": 'The package of Debian and Ubuntu that holds the library, or several that serve alike with " | " between them, such as "libasound2t64 | libasound2".',
                },
            },
        }
        return ContributionType(
            name=CoreContributions.SYSTEM_LIBRARY,
            platforms=frozenset({"linux"}),
            schema=MappingProxyType(schema),
            identity=("name",),
            merge=MergeMode.UNIQUE,
            description="A library of Linux that the plugin reaches in the system.",
        )

    @staticmethod
    def development_environment(platforms: frozenset[str]) -> ContributionType:
        """The environment variables that the processes of the Debug runs of an app take, such as the id of the app that the SDK of a store reads outside its client, which no product carries."""
        schema = {"type": "object", "minProperties": 1, "propertyNames": {"pattern": "^[A-Z_][A-Z0-9_]*$"}, "additionalProperties": {"type": "string"}}
        return ContributionType(
            name=CoreContributions.DEVELOPMENT_ENVIRONMENT,
            platforms=platforms,
            schema=MappingProxyType(schema),
            identity=(),
            merge=MergeMode.DICTIONARY,
            description="Environment variables of the processes of the Debug runs of the app.",
        )

    @staticmethod
    def binary_fields(description: str) -> dict[str, object]:
        """The fields of a binary that a plugin ships for every architecture of a target, one `file` for every architecture or `files` by the names of the architectures, such as `x86_64` and `arm64-v8a`."""
        return {
            "type": "object",
            "additionalProperties": False,
            "required": ["name"],
            "oneOf": [{"required": ["file"]}, {"required": ["files"]}],
            "properties": {
                "name": {**CoreContributions.NAME, "description": description},
                "file": {**CoreContributions.RELATIVE, "description": "The file for every architecture, a path inside the plugin folder."},
                "files": {
                    "type": "object",
                    "minProperties": 1,
                    "additionalProperties": CoreContributions.RELATIVE,
                    "description": 'The file of each architecture by its name, such as "x86_64" or "arm64-v8a", a path inside the plugin folder.',
                },
            },
        }

    @staticmethod
    def product_types(platforms: frozenset[str], places: str) -> dict[str, ContributionType]:
        """The binaries and files that a plugin puts into the product of the platforms of a backend, which `places` says where the backend places them."""
        library = {**CoreContributions.binary_fields('The name of the file of the library in the product, such as "libvendor.so" or "vendor.dll".')}
        helper = {**CoreContributions.binary_fields('The name of the executable in the product, such as "vendor-helper" or "vendor-helper.exe".')}
        product_file = {
            "type": "object",
            "additionalProperties": False,
            "required": ["file", "destination"],
            "properties": {
                "file": {**CoreContributions.RELATIVE, "description": "The file, a path inside the plugin folder."},
                "destination": {**CoreContributions.RELATIVE, "description": 'Its path inside the folder of the app in the product, such as "vendor/servers.json".'},
            },
        }
        launcher = {
            "type": "object",
            "additionalProperties": False,
            "required": ["executable"],
            "properties": {"executable": {**CoreContributions.NAME, "description": "The name of a helper executable of the plugin, which starts the app."}},
        }
        notice = {
            "type": "object",
            "additionalProperties": False,
            "required": ["name", "license", "file"],
            "properties": {
                "name": {**CoreContributions.NAME, "description": 'The name of the software that the license covers, such as "vendor-sdk".'},
                "license": {
                    "type": "string",
                    "pattern": r"^[A-Za-z0-9.+()-]+( [A-Za-z0-9.+()-]+)*$",
                    "description": 'The SPDX name of the license, such as "MIT", or "LicenseRef-" with a name of its own for a license that SPDX does not list.',
                },
                "file": {**CoreContributions.RELATIVE, "description": "The text of the license, a path inside the plugin folder."},
            },
        }
        kinds = (
            (CoreContributions.PRODUCT_LIBRARY, library, ("name",), MergeMode.UNIQUE, f"A prebuilt library that the product carries, which {places}."),
            (CoreContributions.HELPER_EXECUTABLE, helper, ("name",), MergeMode.UNIQUE, f"A prebuilt executable that the product carries, which {places}."),
            (CoreContributions.PRODUCT_FILE, product_file, ("destination",), MergeMode.UNIQUE, "A file that the product carries at a path of the folder of the app."),
            (CoreContributions.LAUNCHER, launcher, (), MergeMode.EXCLUSIVE, "The helper executable that the packages, the installers and the entries of the system start instead of the app."),
            (CoreContributions.LICENSE, notice, ("name",), MergeMode.UNIQUE, "A license that the notices of the product hold."),
        )
        return {
            name: ContributionType(name=name, platforms=platforms, schema=MappingProxyType(schema), identity=identity, merge=merge, description=description)
            for name, schema, identity, merge, description in kinds
        }
