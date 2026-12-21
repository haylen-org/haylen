class WebSiteFiles:
    """The names of the files of a site that the web backend makes and that the checks and the servers of the web read: the configuration that the page reads, the zipped package that the web player plays, the headers that the server sends with every file, the web app manifest and the one service worker of the site."""

    CONFIG = "config.json"
    ARCHIVE = "app.zip"
    HEADERS = "headers.json"
    MANIFEST = "manifest.webmanifest"
    SERVICE_WORKER = "haylen-service-worker.js"
