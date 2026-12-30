import json
from pathlib import Path
from types import MappingProxyType

from haylen.content.content_profile import ContentProfile
from haylen.content.content_tool import ContentTool
from haylen.content.key_folder import KeyFolder
from haylen.content.model_tool import ModelTool
from haylen.content.package_assets import PackageAssets
from haylen.content.protected_release import ProtectedRelease
from haylen.content.release_inspection import ReleaseInspection
from haylen.content.release_package import ReleasePackage
from haylen.content.release_start import ReleaseStart
from haylen.content.shader_packages import ShaderPackages
from haylen.core.errors.missing_release_error import MissingReleaseError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_manifest import AppManifest
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_product import ResolvedProduct
from haylen.resolution.language_runtimes import LanguageRuntimes
from haylen.shaders.hlsl_bytecode import HlslBytecode


class ReleaseTool:
    """The content tool at work on the protected releases of apps, with the keys of each app: it builds and examines them. A release lives in `build/apps/<app>-<hash>/release/<profile>/`, which the targets of one content profile share, next to the build cache of the content, and every build follows the release before it, so the chunks that did not change keep their shards. Backends build the release of a resolved product, compile in the bootstrap and inspect the built product, and the content commands verify, inspect, compare and publish it."""

    BOOTSTRAP_FILE = "HaylenBootstrap.cpp"
    # The bootstrap holds the sealed keys of the app, so only its owner reads it.
    BOOTSTRAP_MODE = 0o600
    # Why the keys of an app need the identifier that `haylen.json` names.
    KEYS_IDENTIFIER = "The content keys of an app are kept per identifier, so no two apps share them"

    def __init__(self, context: ToolingContext, tool: ContentTool, model_tool: ModelTool) -> None:
        self.context = context
        self.tool = tool
        self.model_tool = model_tool

    @staticmethod
    def of(context: ToolingContext, product: ResolvedProduct) -> ReleaseTool:
        """The protected releases of a product with the content tool and the model tool that the pipeline located for it."""
        return ReleaseTool(context, ContentTool(context, product.content_tool), ModelTool(context, product.model_tool))

    @staticmethod
    def root(app: AppManifest) -> Path:
        return ProductFolders.app_folder(app.folder) / "release"

    @staticmethod
    def folder(app: AppManifest, name: str) -> Path:
        """The folder of the last protected release of an app by the name of its release: its content profile, or the profile and the variant of the app."""
        return ReleaseTool.root(app) / name

    @staticmethod
    def signer_file(app: AppManifest, name: str) -> Path:
        """The record of the identifier and the signing key that signed the last release of an app by the name of its release."""
        return ReleaseTool.root(app) / f"{name}.signer.json"

    def key_folder(self, app: AppManifest) -> KeyFolder:
        return KeyFolder.of(app.require_identifier(ReleaseTool.KEYS_IDENTIFIER), self.context.environment)

    def keys(self, app: AppManifest) -> Path:
        """Returns the key folder of an app, creating its keys on the machine of the developer the first time."""
        return self.key_folder(app).ensure(self.tool)

    def last_of_these_keys(self, app: AppManifest, name: str, signer: dict[str, str]) -> Path | None:
        """Returns the last release of the build folder when the same identifier and signing key made it, since a release of another identifier or of other keys is no earlier release of this app, such as the one left behind when the app takes a new identifier."""
        folder = ReleaseTool.folder(app, name)
        if not (folder / ProtectedRelease.MANIFESTS[0]).is_file():
            return None
        record = ReleaseTool.signer_file(app, name)
        if record.is_file() and json.loads(record.read_text(encoding="utf-8")) == signer:
            return folder
        self.context.terminal.note(f'The last release in `{Repository.shown(folder)}` was not signed by the keys of "{signer["identifier"]}", so it counts as no earlier release of this app.')
        return None

    def build(self, source: ReleasePackage, profile: str, previous: Path | None = None) -> ProtectedRelease:
        """Builds the protected release of a package for a content profile and warns when it is larger than the store of the profile accepts. The release follows the one that `previous` names, such as the release that shipped last, which continuous integration keeps, or else the last release of the build folder that the same identifier and keys signed. The release of a variant of the app lives under the name of its profile followed by the name of the variant, such as `apple-clip`."""
        app = source.app
        name = ReleaseTool.release_name(source, profile)
        PackageAssets(self.context, self.tool, self.model_tool).update(source.package)
        key_folder = self.key_folder(app)
        keys = key_folder.ensure(self.tool)
        signer = key_folder.signer()
        root = ReleaseTool.root(app)
        folder = ReleaseTool.folder(app, name)
        staging = root / f"{name}.new"
        Folders.remove(staging)
        package = self.stage(source, name)

        command: list[object] = ["build", package, "--keys", keys, "--profile", profile, "--build", app.build, "--output", staging, "--cache", root.parent / "content-cache"]
        earlier = previous.resolve() if previous is not None else self.last_of_these_keys(app, name, signer)
        if earlier is not None:
            command += ["--previous", earlier]
        content = ContentProfile.of(profile)
        if content.shard_target is not None:
            command += ["--shard-target", content.shard_target]
        compiled = LanguageRuntimes.compiled_code(source.contributions)
        if compiled:
            command += ["--compiled-code", ",".join(compiled)]
        variant = "" if source.variant is None else f' and its variant "{source.variant}"'
        self.context.terminal.step(f'Building the protected release of `{Repository.shown(app.folder)}` for the profile "{profile}"{variant}')
        self.tool.run(command)
        Folders.remove(folder)
        staging.rename(folder)
        ReleaseTool.signer_file(app, name).write_text(json.dumps(signer), encoding="utf-8")

        shipped = root / f"{name}.shipped"
        packs = root / f"{name}.packs"
        Folders.remove(shipped)
        Folders.remove(packs)
        if not source.content_server and not source.packs:
            self.warn_store_size(folder, content)
            return ProtectedRelease(profile, folder, folder, MappingProxyType({}))

        # The shards of named packs go to the stores that deliver them, and with a server the shards that only later deliveries use stay in the release, which "content publish" puts on the server.
        stage: list[object] = ["stage", folder, "--keys", keys, "--output", shipped, "--app", package, "--packs", packs]
        if not source.content_server:
            stage.append("--ship-deferred")
        self.tool.run(stage)
        self.warn_store_size(shipped, content)
        return ProtectedRelease(profile, folder, shipped, ReleaseTool.pack_folders(packs))

    def stage(self, source: ReleasePackage, name: str) -> Path:
        """Brings the copy of a package that its release is built from up to date, by the name of the release, with the bytecode of its HLSL for Windows and without the shader code that no device of its target reads."""
        package = source.package.stage(ReleaseTool.staged(source.app, name))
        if source.package.platform == HlslBytecode.SYSTEM:
            HlslBytecode(self.context).add(source.app, source.package, package)
        needs = ShaderPackages.needs(source.shader_languages)
        if needs:
            self.tool.run(["trim", package, *needs])
        return package

    @staticmethod
    def staged(app: AppManifest, name: str) -> Path:
        """The copy of the package of an app that its release of that name is built from."""
        return ReleaseTool.root(app) / f"{name}.package"

    @staticmethod
    def pack_folders(packs: Path) -> MappingProxyType[str, Path]:
        found = {path.name: path for path in sorted(packs.iterdir()) if path.is_dir()} if packs.is_dir() else {}
        return MappingProxyType(found)

    def warn_store_size(self, folder: Path, profile: ContentProfile) -> None:
        if profile.store_limit is None:
            return
        size = ProtectedRelease.size(folder)
        if size > profile.store_limit:
            self.context.terminal.warning(
                f"The protected release `{Repository.shown(folder)}` holds {size} bytes, more than {profile.store_limit_words}.",
                "Keep the content of the app within the limit, since the store refuses a larger app.",
            )

    @staticmethod
    def last(app: AppManifest, profile: str, folder: Path | None = None) -> ProtectedRelease:
        """Returns the release in `folder`, or else the last release of the app for a profile, which the content commands examine without building again."""
        release = folder.resolve() if folder is not None else ReleaseTool.folder(app, profile)
        if not (release / ProtectedRelease.MANIFESTS[0]).is_file():
            raise MissingReleaseError(f'The folder `{Repository.shown(release)}` holds no protected release. Build one with "haylen content build" and the target of the profile "{profile}".')
        root = ReleaseTool.root(app)
        shipped = root / f"{profile}.shipped"
        # A release that a command names by its folder is examined alone, without the part of it that shipped.
        if folder is not None or not shipped.is_dir():
            return ProtectedRelease(profile, release, release, MappingProxyType({}))
        return ProtectedRelease(profile, release, shipped, ReleaseTool.pack_folders(root / f"{profile}.packs"))

    def start(self, source: ReleasePackage, release: ProtectedRelease) -> ReleaseStart:
        """What a page downloads of a release before the app starts, which the content tool finds in the manifests."""
        boot = ReleaseTool.root(source.app) / "app-files"
        Folders.remove(boot)
        package = ReleaseTool.staged(source.app, ReleaseTool.release_name(source, release.profile))
        staged = json.loads(self.tool.capture(["stage", release.folder, "--keys", self.keys(source.app), "--output", boot, "--app", package, "--app-only", "--json"]))
        Folders.remove(boot)
        return ReleaseStart(tuple(sorted(staged["shipped"])), staged["start"]["bytes"], staged["start"]["languages"])

    def bootstrap_source(self, app: AppManifest, profile: str) -> bytes:
        """Returns the source of the bootstrap that the release build of an app compiles in, with its identity, its build, its public signing key and its content keys sealed. It is the same for the same keys, so a generated tree writes it only when the keys change, with `BOOTSTRAP_MODE`."""
        file = ReleaseTool.root(app) / f"{profile}.bootstrap" / ReleaseTool.BOOTSTRAP_FILE
        self.tool.run(["bootstrap", "--keys", self.keys(app), "--profile", profile, "--build", app.build, "--output", file])
        return file.read_bytes()

    def inspection(self, source: ReleasePackage, profile: str) -> ReleaseInspection:
        """Returns the inspection of the built products of a package and a content profile, which knows the keys of the app and the copy of the package that the release was built from."""
        name = ReleaseTool.release_name(source, profile)
        secrets = KeyFolder.of(source.app.require_identifier(ReleaseTool.KEYS_IDENTIFIER), self.context.environment).secrets()
        return ReleaseInspection(source, secrets, ReleaseTool.folder(source.app, name), ReleaseTool.staged(source.app, name))

    @staticmethod
    def release_name(source: ReleasePackage, profile: str) -> str:
        """The name of the release of a package for a content profile: the profile, or the profile and the variant of the app."""
        return profile if source.variant is None else f"{profile}-{source.variant}"

    def verify(self, app: AppManifest, release: Path) -> str:
        """Authenticates every chunk of a release and returns the report of the tool."""
        return self.tool.capture(["verify", release, "--keys", self.keys(app)])

    def inspect(self, app: AppManifest, release: Path, chunks: bool) -> str:
        """Returns the manifests, shards and files of a release, and every chunk with `chunks`."""
        return self.tool.capture(["inspect", release, "--keys", self.keys(app), *(["--chunks"] if chunks else [])])

    def diff(self, app: AppManifest, earlier: Path, later: Path) -> str:
        """Returns what an app that holds the earlier release downloads to reach the later one."""
        return self.tool.capture(["diff", earlier.resolve(), later.resolve(), "--keys", self.keys(app)])

    def publish(self, source: ReleasePackage, profile: str, channel: str, tree: Path) -> str:
        """Publishes the content of a package as the next generation of a channel of a publication tree. The first generation of a channel keeps the shards of the last release that ships with the app, so installed apps download only what changed, and every generation puts the shards of that release on the server. A last release that another identifier or other keys signed stays out, since no app that it ships with reads this channel."""
        app = source.app
        PackageAssets(self.context, self.tool, self.model_tool).update(source.package)
        root = ReleaseTool.root(app)
        package = self.stage(source, profile)
        key_folder = self.key_folder(app)
        keys = key_folder.ensure(self.tool)
        release = self.last_of_these_keys(app, profile, key_folder.signer())
        shipped = ["--release", release] if release is not None and (release / ProtectedRelease.MANIFESTS[1]).is_file() else []
        command: list[object] = ["publish", package, "--keys", keys, "--profile", profile, "--build", app.build, "--channel", channel, "--output", tree.resolve()]
        self.context.terminal.step(f'Publishing the content of `{Repository.shown(app.folder)}` to the channel "{channel}" of `{Repository.shown(tree)}`')
        return self.tool.capture([*command, "--cache", root.parent / "content-cache", *shipped])

    def compact(self, app: AppManifest, tree: Path, keep: int, oldest_build: int | None) -> str:
        """Removes the manifests and packs of a publication tree that no channel reaches within its last `keep` generations and that no release of the app names, where the releases of builds before `oldest_build` no longer count."""
        return self.tool.capture(["compact", tree.resolve(), "--keys", self.keys(app), "--keep", keep, *(["--oldest-build", oldest_build] if oldest_build is not None else [])])

    def show_keys(self, app: AppManifest, rotate: bool) -> str:
        """Returns the key IDs and the public signing key of an app, after adding a content key for the next builds with `rotate`."""
        return self.tool.capture(["keys", "rotate" if rotate else "show", self.keys(app)])
