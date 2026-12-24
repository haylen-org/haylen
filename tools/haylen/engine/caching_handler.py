import urllib.parse

from haylen.development.web_handler import WebHandler


class CachingHandler(WebHandler):
    """Serves a site as a host that lets browsers keep every file for a year besides the page itself, so a page that reads a file by an address that stays the same from one build to the next gets the file of an earlier visit."""

    PAGES = ("/", "/index.html")
    KEPT = "public, max-age=31536000"
    ASKED = "no-cache"

    def caching(self) -> str:
        return CachingHandler.ASKED if urllib.parse.urlsplit(self.path).path in CachingHandler.PAGES else CachingHandler.KEPT
