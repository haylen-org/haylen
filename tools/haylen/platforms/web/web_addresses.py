import hashlib
import json
import re
from collections.abc import Mapping
from pathlib import Path
from urllib.parse import quote, unquote

from haylen.content.protected_release import ProtectedRelease
from haylen.model.plugin_list import PluginList
from haylen.model.web_site_files import WebSiteFiles
from haylen.platforms.web.web_policy import WebPolicy
from haylen.platforms.web.web_project import WebProject


class WebAddresses:
    """The addresses of the files of a release site, which change with the content of each file, so a browser that visited an earlier build never mixes its files with those of the new one. An address is the path of the file followed by `?v=` and its digest, the first `DIGEST_LENGTH` hexadecimal digits of the SHA-256 of its content, and this class alone makes one. The site keeps the addresses where the page reads the names: `index.html` in its attributes and its import map, which leads every import of a web module to one address, `haylen-plugins.json` in the scripts of the plugins, the service worker in what it imports, and `config.json` in `addresses`, which the loader and the runtime look every other file up in. The page names `config.json` by its address too and is written last, so the page alone decides which build a browser opens, and an old page gets its whole old build from the cache. A shard keeps its own name as its address, since a shard with other content takes another name. The files of `NAMED` and those of `.well-known/` have no address, since the browser, the server or the page asks for them by their names."""

    DIGEST_LENGTH = 16
    MARK = "?v="
    INDEX = "index.html"
    KEY = "addresses"
    NAMED = frozenset({INDEX, WebSiteFiles.HEADERS, WebSiteFiles.MANIFEST, WebSiteFiles.SERVICE_WORKER})
    MODULES = (".js", ".mjs")
    ATTRIBUTE = re.compile(r"""\b(href|src|data-config)=(["'])(?:\./)?([^"'?#]+)\2""")
    IMPORT_MAP = re.compile(r'(<script type="importmap">)(.*?)(</script>)', re.DOTALL)
    USED = re.compile(r"""["'](?:\./)?([^"'?#:\s]+)\?v=([0-9a-f]{16})["']""")

    def __init__(self, folder: Path) -> None:
        self.folder = folder
        self.names = sorted(path.relative_to(folder).as_posix() for path in folder.rglob("*") if path.is_file())

    def has_address(self, name: str) -> bool:
        return name in self.names and name not in WebAddresses.NAMED and not name.startswith(f"{WebProject.WELL_KNOWN}/")

    def digest(self, name: str) -> str:
        return hashlib.sha256((self.folder / name).read_bytes()).hexdigest()[: WebAddresses.DIGEST_LENGTH]

    def address(self, name: str) -> str:
        if name.endswith(ProtectedRelease.SHARD_SUFFIX):
            return name
        return f"{quote(name)}{WebAddresses.MARK}{self.digest(name)}"

    def looked_up(self) -> dict[str, str]:
        """The addresses of `config.json` by the names of their files: every file with an address but `config.json` itself and those of the plugins, which the import map and the list of the plugins name."""
        plugins = (f"{WebProject.PLUGINS}/", f"{WebProject.PLUGIN_SCRIPTS}/")
        return {name: self.address(name) for name in self.names if self.has_address(name) and name != WebSiteFiles.CONFIG and not name.startswith(plugins)}

    def write(self) -> None:
        """Puts the addresses into the finished files of the site, each file after those that it names, so nothing may change a file after this."""
        self.write_plugins()
        self.write_service_worker()
        config = self.folder / WebSiteFiles.CONFIG
        described = json.loads(config.read_text(encoding="utf-8")) | {WebAddresses.KEY: self.looked_up()}
        config.write_text(json.dumps(described, indent=4) + "\n", encoding="utf-8", newline="\n")
        self.write_page()

    def write_plugins(self) -> None:
        path = self.folder / PluginList.FILE
        listed = json.loads(path.read_text(encoding="utf-8"))
        for plugin in listed["plugins"]:
            for script in plugin.get("scripts", ()):
                if self.has_address(script["src"]):
                    script["src"] = self.address(script["src"])
        path.write_text(json.dumps(listed, indent=4) + "\n", encoding="utf-8", newline="\n")

    def write_service_worker(self) -> None:
        path = self.folder / WebSiteFiles.SERVICE_WORKER
        if not path.is_file():
            return
        text = path.read_text(encoding="utf-8")
        for name in self.names:
            if name.startswith(f"{WebProject.PLUGIN_SCRIPTS}/"):
                text = text.replace(json.dumps(name), json.dumps(self.address(name)))
        path.write_text(text, encoding="utf-8", newline="\n")

    def write_page(self) -> None:
        """Names the files of the page by their addresses. The policy of the page names the import map by its hash, which follows the new map."""
        page = self.folder / WebAddresses.INDEX
        text = WebAddresses.ATTRIBUTE.sub(self.named, page.read_text(encoding="utf-8"))
        found = WebAddresses.IMPORT_MAP.search(text)
        if found is not None:
            earlier = found.group(2)
            mapped = self.import_map(json.loads(earlier))
            text = text[: found.start(2)] + mapped + text[found.end(2) :]
            text = text.replace(*(WebPolicy.hash(script).strip("'") for script in (earlier, mapped)))
        page.write_text(text, encoding="utf-8", newline="\n")

    def named(self, attribute: re.Match[str]) -> str:
        name = unquote(attribute.group(3))
        if not self.has_address(name):
            return attribute.group(0)
        return f"{attribute.group(1)}={attribute.group(2)}{self.address(name)}{attribute.group(2)}"

    def import_map(self, described: Mapping[str, Mapping[str, str]]) -> str:
        """The import map with the address of every module of the plugins under its plain path too, which a browser looks up for the import of one module by another beside it, so each module loads once, whoever imports it and by whichever name."""
        modules = {f"./{quote(name)}": f"./{self.address(name)}" for name in self.names if name.startswith(f"{WebProject.PLUGINS}/") and name.endswith(WebAddresses.MODULES)}
        imports = {name: modules.get(quote(module), module) for name, module in described["imports"].items()}
        return json.dumps({**described, "imports": imports | modules}, separators=(",", ":"))

    def problems(self) -> list[str]:
        """What is wrong with the addresses of a release site: a file that `config.json` names no address of, an address of a file that the site lacks, or a file that changed after the build wrote its address."""
        config = json.loads((self.folder / WebSiteFiles.CONFIG).read_text(encoding="utf-8"))
        given = config.get(WebAddresses.KEY)
        if given is None:
            return ['The file "config.json" of the site names no addresses, so browsers would mix the files of two builds. Build the app again.']

        problems = [f'The file "config.json" of the site names no address of "{name}", which the page then cannot load.' for name in self.looked_up() if name not in given]
        for name, digest in sorted(self.used(given)):
            if name not in self.names:
                problems.append(f'The site lacks "{name}", which its page loads.')
            elif digest and self.digest(name) != digest:
                problems.append(f'The file "{name}" of the site changed after the build, so browsers would keep the copy of an earlier visit.')
        return [f"{problem} Build the app again." for problem in problems]

    def used(self, given: Mapping[str, str]) -> set[tuple[str, str]]:
        """The files that the site names with the digest of each address, which is empty for a shard."""
        used = {(name, address.partition(WebAddresses.MARK)[2]) for name, address in given.items()}
        texts = [(self.folder / WebAddresses.INDEX).read_text(encoding="utf-8")]
        listed = json.loads((self.folder / PluginList.FILE).read_text(encoding="utf-8"))
        texts += [json.dumps(plugin.get("scripts", ())) for plugin in listed["plugins"]]
        worker = self.folder / WebSiteFiles.SERVICE_WORKER
        if worker.is_file():
            texts.append(worker.read_text(encoding="utf-8"))
        return used | {(unquote(name), digest) for text in texts for name, digest in WebAddresses.USED.findall(text)}
