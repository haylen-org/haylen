import base64
import hashlib
from collections.abc import Mapping, Sequence
from dataclasses import dataclass
from types import MappingProxyType
from typing import ClassVar

from haylen.model.merged_contribution import MergedContribution


@dataclass(frozen=True)
class WebPolicy:
    """The policy of the site of an app: the page carries its whole Content Security Policy in a `<meta>` element before every script and style, and `headers.json` names for the server what only a header applies, the directives of `HEADER_ONLY`, the Permissions-Policy and cross-origin isolation, none of which changes with the content of the site, so a server that took them once stays right after every build. The policy holds the Content Security Policy that the runtime needs, with the sources that the `web.policy` contributions of the plugins and the app add, the addresses of the scripts of the `web.script` contributions and the hashes of the inline scripts of the page, the Permissions-Policy of the features that they allow and the headers of cross-origin isolation when one of them needs it. A source that a directive without sources of its own gains joins the sources of `default-src`, or those of `script-src` and `style-src` for their directives of elements and attributes, so adding a source never takes one away."""

    # What the runtime needs: its scripts and WebAssembly from the site, the blobs of the splash logo and the videos of the app, the inline styles of the overlays of plugins, workers from the site, and any server that the app connects to, through HTTP, WebSocket or WebTransport.
    BASE: ClassVar[Mapping[str, tuple[str, ...]]] = MappingProxyType(
        {
            "default-src": ("'self'",),
            "script-src": ("'self'", "'wasm-unsafe-eval'"),
            "style-src": ("'self'", "'unsafe-inline'"),
            "img-src": ("'self'", "data:", "blob:"),
            "media-src": ("'self'", "blob:"),
            "font-src": ("'self'", "data:"),
            "connect-src": ("*", "data:", "blob:", "ws:", "wss:"),
            "worker-src": ("'self'", "blob:"),
            "object-src": ("'none'",),
            "base-uri": ("'self'",),
        }
    )
    FALLBACK = "default-src"
    # The directives of elements and attributes that a browser reads in place of a directive of the base, whose sources they therefore repeat.
    NARROWER: ClassVar[Mapping[str, str]] = MappingProxyType({"script-src-elem": "script-src", "script-src-attr": "script-src", "style-src-elem": "style-src", "style-src-attr": "style-src"})
    NONE = "'none'"
    # The directives that a `<meta>` element cannot carry, which only the header of the server applies.
    HEADER_ONLY = frozenset({"frame-ancestors", "report-uri", "sandbox"})
    # A feature of the Permissions-Policy that allows every origin, or the origin of the page.
    KEYWORDS = frozenset({"*", "self"})
    CONTENT_SECURITY_POLICY = "Content-Security-Policy"
    PERMISSIONS_POLICY = "Permissions-Policy"
    OPENER_POLICY = "Cross-Origin-Opener-Policy"
    EMBEDDER_POLICY = "Cross-Origin-Embedder-Policy"

    content_security: Mapping[str, tuple[str, ...]]
    permissions: Mapping[str, tuple[str, ...]]
    isolated: bool

    @staticmethod
    def of(policies: Sequence[MergedContribution], scripts: Sequence[str], inline_scripts: Sequence[str], features: Sequence[str]) -> WebPolicy:
        """Joins the base policy with the merged `web.policy` contribution, the addresses of the scripts that the page loads from other servers, the inline scripts of the page and the features of the Permissions-Policy that the engine uses for the sections of `haylen.json`, which the page allows for its own origin."""
        values: Mapping[str, object] = policies[0].fields["values"] if policies else {}
        added = {directive: tuple(sources) for directive, sources in values.get("contentSecurityPolicy", {}).items()}
        added["script-src"] = (*added.get("script-src", ()), *scripts, *(WebPolicy.hash(script) for script in inline_scripts))

        directives = {directive: list(sources) for directive, sources in WebPolicy.BASE.items()}
        for directive in sorted(added, key=lambda name: name in WebPolicy.NARROWER):
            sources = added[directive]
            current = directives.setdefault(directive, list(WebPolicy.wider(directive, directives)))
            if sources and current == [WebPolicy.NONE]:
                current.clear()
            current.extend(source for source in sources if source not in current)

        permissions = {feature: tuple(origins) for feature, origins in values.get("permissionsPolicy", {}).items()}
        for feature in features:
            origins = permissions.get(feature, ())
            if "*" not in origins and "self" not in origins:
                permissions[feature] = ("self", *origins)
        content_security = MappingProxyType({directive: tuple(sources) for directive, sources in directives.items()})
        return WebPolicy(content_security, MappingProxyType(permissions), values.get("crossOriginIsolated") is True)

    @staticmethod
    def wider(directive: str, directives: Mapping[str, Sequence[str]]) -> Sequence[str]:
        """The sources that a browser applies while a policy leaves the directive out, which the directive therefore repeats: those of `script-src` or `style-src` for its elements and attributes and those of `default-src` for every other kind of file. A directive that names no kind of file, such as `frame-ancestors` or `sandbox`, has none and holds exactly what the plugins and the app give it."""
        if directive in WebPolicy.NARROWER:
            return directives[WebPolicy.NARROWER[directive]]
        return WebPolicy.BASE[WebPolicy.FALLBACK] if directive.endswith("-src") else ()

    @staticmethod
    def hash(script: str) -> str:
        """The source of an inline script of the page, the base64 of the SHA-256 of its text."""
        digest = hashlib.sha256(script.encode("utf-8")).digest()
        return f"'sha256-{base64.b64encode(digest).decode('ascii')}'"

    def content_security_policy(self, header: bool) -> str:
        """The directives of the Content Security Policy that only a header applies, or for the `<meta>` element every other one."""
        return "; ".join(f"{directive} {' '.join(sources)}".strip() for directive, sources in self.content_security.items() if (directive in WebPolicy.HEADER_ONLY) is header)

    def permissions_policy(self) -> str:
        features = []
        for feature, origins in self.permissions.items():
            allowed = " ".join(origin if origin in WebPolicy.KEYWORDS else f'"{origin}"' for origin in origins)
            features.append(f"{feature}=*" if origins == ("*",) else f"{feature}=({allowed})")
        return ", ".join(features)

    def headers(self) -> dict[str, str]:
        """The headers that the server of the site sends with every file."""
        headers = {}
        if WebPolicy.HEADER_ONLY & self.content_security.keys():
            headers[WebPolicy.CONTENT_SECURITY_POLICY] = self.content_security_policy(header=True)
        if self.permissions:
            headers[WebPolicy.PERMISSIONS_POLICY] = self.permissions_policy()
        if self.isolated:
            headers[WebPolicy.OPENER_POLICY] = "same-origin"
            headers[WebPolicy.EMBEDDER_POLICY] = "require-corp"
        return headers
