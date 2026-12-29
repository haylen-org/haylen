import io
import shutil
import xml.etree.ElementTree as ElementTree
from pathlib import Path
from types import MappingProxyType

from haylen.cmake.cmake_tree import CMakeTree
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.folders import Folders
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_languages import AppLanguages
from haylen.model.build_product import BuildProduct
from haylen.model.file_type import FileType
from haylen.model.package_request import PackageRequest
from haylen.platforms.desktop.desktop_app import DesktopApp
from haylen.platforms.desktop.desktop_links import DesktopLinks
from haylen.platforms.desktop.windows_resources import WindowsResources


class DesktopMsix:
    """The package format `msix`, which packs the Release build of a Windows app as an MSIX package, which Windows installs and the Microsoft Store takes: the folder of the installed app with the logos and the package manifest `AppxManifest.xml` of the folder `resources/msix` of the project, which the section `windows` of `haylen.json` replaces through its `files`, and which the backend completes with the identifier, the version, the names and the executable of the app, the subject of the certificate that signs the package as its publisher, unless the manifest names the identity that the Microsoft Store gave the app, the architecture of the build, the oldest version of Windows and the URL schemes and the types of files of the plugins. The `makeappx` of the Windows SDK packs it, and the `signing.cmake` of the project signs it with the certificate that the environment names, since Windows installs no MSIX package without a signature, while a package with the publisher of the Microsoft Store needs none, since the store signs it."""

    FORMAT = "msix"
    RESOURCES = "resources/msix"
    MANIFEST = "AppxManifest.xml"
    FOUNDATION = "http://schemas.microsoft.com/appx/manifest/foundation/windows10"
    UAP = "http://schemas.microsoft.com/appx/manifest/uap/windows10"
    UAP3 = "http://schemas.microsoft.com/appx/manifest/uap/windows10/3"
    RESTRICTED = "http://schemas.microsoft.com/appx/manifest/foundation/windows10/restrictedcapabilities"
    ARCHITECTURES = MappingProxyType({"x86_64": "x64", "arm64": "arm64"})
    CERTIFICATE = "HAYLEN_WINDOWS_CERTIFICATE"
    THUMBPRINT = "HAYLEN_WINDOWS_CERTIFICATE_THUMBPRINT"
    # Reads the subject of the certificate that the environment names, with the password of its file from the environment too, so no secret reaches a command line.
    SUBJECT = (
        "if ($env:HAYLEN_WINDOWS_CERTIFICATE_THUMBPRINT) { (Get-Item -LiteralPath ('Cert:\\CurrentUser\\My\\' + $env:HAYLEN_WINDOWS_CERTIFICATE_THUMBPRINT)).Subject }"
        " else { (New-Object System.Security.Cryptography.X509Certificates.X509Certificate2($env:HAYLEN_WINDOWS_CERTIFICATE, $env:HAYLEN_WINDOWS_CERTIFICATE_PASSWORD)).Subject }"
    )

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def package(self, product: BuildProduct, request: PackageRequest) -> tuple[str, ...]:
        resolved = product.prepared.product
        if request.options:
            raise InvalidOptionError(f'The format "{DesktopMsix.FORMAT}" takes no options.')
        if resolved.platform != "windows":
            raise InvalidOptionError(f'The format "{DesktopMsix.FORMAT}" packages Windows apps, and this build is for "{resolved.platform}". Package it as "installer" instead.')
        if Host.system() != "windows":
            raise MissingToolchainError(f'The Windows SDK makes MSIX packages on Windows alone, and this machine runs "{Host.system()}".')
        app = DesktopApp.of_product(resolved)
        project = product.prepared.project
        template = (project / DesktopMsix.RESOURCES / DesktopMsix.MANIFEST).read_text(encoding="utf-8")
        signed = bool(self.context.environment.get(DesktopMsix.CERTIFICATE) or self.context.environment.get(DesktopMsix.THUMBPRINT))
        publisher = self.publisher(DesktopMsix.element(ElementTree.fromstring(template), "Identity").get("Publisher", ""), signed)
        if not signed and WindowsResources.numbers(app, resolved.app.origin)[0] == 0:
            raise InvalidManifestError(
                f'The "version" "{app.version}" of `{resolved.app.origin}` starts with 0, and the Microsoft Store, the only one that takes a package without a certificate, refuses such a version. Raise it to "1.0.0" or higher, or name a certificate in the environment to sign a package that people install themselves.',
                origin=resolved.app.origin,
            )
        staging = product.prepared.folders.root / DesktopMsix.FORMAT
        Folders.remove(staging)
        shutil.copytree(product.path, staging)
        shutil.copytree(project / DesktopMsix.RESOURCES, staging, dirs_exist_ok=True)
        architecture = DesktopMsix.ARCHITECTURES[resolved.primary.target.architecture]
        minimum = f"{resolved.primary.minimum_system_version.value}.0"
        manifest = DesktopMsix.manifest(
            template,
            app,
            resolved.app.origin,
            publisher,
            architecture,
            minimum,
            DesktopLinks.schemes(resolved.primary),
            FileType.of(resolved.primary),
            AppLanguages.of(resolved.app),
        )
        (staging / DesktopMsix.MANIFEST).write_text(manifest, encoding="utf-8")

        self.context.terminal.step(f"Packaging `{Repository.shown(resolved.app.folder)}` as an MSIX package")
        request.output.mkdir(parents=True, exist_ok=True)
        package = request.output / f"{app.executable}-{app.version}-{architecture}.msix"
        self.context.process.run([self.makeappx(), "pack", "/o", "/d", staging, "/p", package])
        if signed:
            tree = CMakeTree.of_product(self.context, product.prepared.folders)
            self.context.process.run(["cmake", f"-DFILE={package}", "-P", project / "signing.cmake"], cwd=tree.folder)
        else:
            self.context.terminal.info("The package stays unsigned, since the environment names no certificate, so only the Microsoft Store takes it, which signs it.")
        self.context.terminal.success(f"Packaged `{Repository.shown(package)}`.")
        return (str(package),)

    def publisher(self, given: str, signed: bool) -> str:
        """The publisher of the package, the subject of the certificate that signs it, which the publisher that the package manifest gives has to match, or that publisher alone for a package that only the Microsoft Store signs."""
        if not signed:
            if given:
                return given
            raise InvalidOptionError(
                f'Windows installs an MSIX package only once it is signed, and the environment names no certificate. Name one with "{DesktopMsix.CERTIFICATE}" or "{DesktopMsix.THUMBPRINT}", as for the installer, or give the "Identity" of "{DesktopMsix.MANIFEST}" the "Publisher" of your account of the Microsoft Store, which signs the package itself.'
            )
        subject = self.context.process.capture(["powershell", "-NoProfile", "-NonInteractive", "-Command", DesktopMsix.SUBJECT]).strip()
        if given and given != subject:
            raise InvalidOptionError(
                f'The package manifest "{DesktopMsix.MANIFEST}" names the publisher "{given}", and the certificate of the environment belongs to "{subject}". Windows installs a package only when both are the same, so sign with the certificate of the publisher, or package without one for the Microsoft Store.'
            )
        return subject

    @staticmethod
    def manifest(
        template: str, app: DesktopApp, origin: str, publisher: str, architecture: str, minimum: str, schemes: tuple[str, ...], file_types: tuple[FileType, ...], languages: tuple[str, ...] = ()
    ) -> str:
        """Completes the package manifest of the template with the values of the app. The Microsoft Store keeps the fourth number of a version for itself and takes only a package that leaves it at 0, so the build number, which grows with every upload, is the third one. Each URL scheme is a protocol that hands the app its link after `--link`, and each type of file an association named by its identifier that hands the app the path of a file after `--file`, as the installer does. The languages of the app, the first of which is its own, replace the one of the template."""
        # A manifest of the app names more namespaces, such as `desktop`, whose prefixes `IgnorableNamespaces` lists, so each one keeps its prefix.
        declared = {prefix: uri for _, (prefix, uri) in ElementTree.iterparse(io.StringIO(template), events=["start-ns"])}
        for prefix, uri in {**declared, "": DesktopMsix.FOUNDATION, "uap": DesktopMsix.UAP, "uap3": DesktopMsix.UAP3, "rescap": DesktopMsix.RESTRICTED}.items():
            ElementTree.register_namespace(prefix, uri)
        root = ElementTree.fromstring(template)
        foundation = f"{{{DesktopMsix.FOUNDATION}}}"
        uap = f"{{{DesktopMsix.UAP}}}"
        major, minor, _, build = WindowsResources.numbers(app, origin)
        identity = DesktopMsix.element(root, "Identity")
        name = identity.get("Name") or app.identifier
        identity.attrib.update({"Name": name, "Publisher": publisher, "Version": f"{major}.{minor}.{build}.0", "ProcessorArchitecture": architecture})
        DesktopMsix.element(root, "Properties/DisplayName").text = app.name
        DesktopMsix.element(root, "Properties/PublisherDisplayName").text = app.company
        if languages:
            resources = DesktopMsix.element(root, "Resources")
            for given in resources.findall(f"{foundation}Resource"):
                resources.remove(given)
            for language in languages:
                ElementTree.SubElement(resources, f"{foundation}Resource", {"Language": language.lower()})
        DesktopMsix.element(root, "Dependencies/TargetDeviceFamily").set("MinVersion", minimum)
        application = DesktopMsix.element(root, "Applications/Application")
        application.set("Executable", f"{app.launcher}.exe")
        visuals = application.find(f"{uap}VisualElements")
        if visuals is None:
            raise InvalidOptionError(f'The package manifest "{DesktopMsix.MANIFEST}" of the MSIX package has no "uap:VisualElements" in its application. Keep the one of the template.')
        visuals.attrib.update({"DisplayName": app.name, "Description": app.description})
        if schemes or file_types:
            extensions = application.find(f"{foundation}Extensions")
            if extensions is None:
                extensions = ElementTree.SubElement(application, f"{foundation}Extensions")
            for scheme in schemes:
                extension = ElementTree.SubElement(extensions, f"{uap}Extension", {"Category": "windows.protocol"})
                ElementTree.SubElement(extension, f"{uap}Protocol", {"Name": scheme, "Parameters": '--link "%1"'})
            uap3 = f"{{{DesktopMsix.UAP3}}}"
            # The associations of the third version of the schema take the command line of a desktop app, and their namespace joins the ones that the manifest names as ignorable, as the other namespaces of its extensions do.
            if file_types:
                root.set("IgnorableNamespaces", f"{root.get('IgnorableNamespaces', '')} uap3".strip())
            for file_type in file_types:
                extension = ElementTree.SubElement(extensions, f"{uap3}Extension", {"Category": "windows.fileTypeAssociation"})
                name = file_type.identifier.lower().replace(".", "-")
                association = ElementTree.SubElement(extension, f"{uap3}FileTypeAssociation", {"Name": name, "Parameters": '--file "%1"'})
                supported = ElementTree.SubElement(association, f"{uap}SupportedFileTypes")
                for file_extension in file_type.extensions:
                    ElementTree.SubElement(supported, f"{uap}FileType", {"ContentType": file_type.mime_types[0]}).text = f".{file_extension.lower()}"
                ElementTree.SubElement(association, f"{uap}DisplayName").text = file_type.name
        # The text of the manifest declares only the namespaces that its elements use, so the list of the ones to ignore names no other.
        written = ElementTree.tostring(root, encoding="unicode")
        root.set("IgnorableNamespaces", " ".join(prefix for prefix in root.get("IgnorableNamespaces", "").split() if f"xmlns:{prefix}=" in written))
        ElementTree.indent(root, "  ")
        return '<?xml version="1.0" encoding="utf-8"?>\n' + ElementTree.tostring(root, encoding="unicode") + "\n"

    @staticmethod
    def element(root: ElementTree.Element, path: str) -> ElementTree.Element:
        """The element of the package manifest at a path of foundation elements, which the manifest of the template holds."""
        qualified = "/".join(f"{{{DesktopMsix.FOUNDATION}}}{part}" for part in path.split("/"))
        found = root.find(qualified)
        if found is None:
            raise InvalidOptionError(f'The package manifest "{DesktopMsix.MANIFEST}" of the MSIX package has no "{path}". Keep the one of the template.')
        return found

    def makeappx(self) -> Path:
        """The `makeappx` on the path, or else the one of the newest Windows SDK."""
        found = shutil.which("makeappx")
        if found is not None:
            return Path(found)
        kits = Path(self.context.environment.get("ProgramFiles(x86)", "C:\\Program Files (x86)")) / "Windows Kits" / "10" / "bin"
        tools = sorted(kits.glob("*/x64/makeappx.exe"), key=lambda tool: [int(part) for part in tool.parent.parent.name.split(".") if part.isdigit()], reverse=True)
        if not tools:
            raise MissingToolchainError('The command "makeappx" was not found. Install the Windows SDK, which makes MSIX packages.')
        return tools[0]
