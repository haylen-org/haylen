package com.haylen.plugins.nativedemo

import android.view.View
import android.webkit.JavascriptInterface
import android.webkit.WebView
import android.webkit.WebViewClient
import dev.haylen.plugin.HaylenView
import dev.haylen.plugin.HaylenViewRequest
import org.json.JSONObject

// The view `page` of the demo, a page of the plugin in a web view, which shows only in the `layered` mode. The page counts the taps on its button and sends each one as the event `tapped`, and sends `loaded` with its title once it loaded.
class NativeDemoPageView private constructor(private val request: HaylenViewRequest) : HaylenView {
    private val web = WebView(request.context())
    private var taps = 0

    init {
        web.settings.javaScriptEnabled = true
        web.addJavascriptInterface(Page(this), "demo")
        web.webViewClient = Client(this)
        web.loadDataWithBaseURL(null, PAGE, "text/html", "utf-8", null)
    }

    override fun view(): View = web

    override fun dispose() {
        web.removeJavascriptInterface("demo")
        web.destroy()
    }

    // The page calls it from the thread of its scripts, so the count moves to the main thread first.
    private fun tapped() {
        web.post {
            taps += 1
            request.send("tapped", JSONObject().put("mode", request.mode()).put("count", taps))
        }
    }

    // The object that the scripts of the page reach as `demo`.
    private class Page(private val owner: NativeDemoPageView) {
        @JavascriptInterface
        fun tapped() {
            owner.tapped()
        }
    }

    // Tells the app the title of the page once the page loaded.
    private class Client(private val owner: NativeDemoPageView) : WebViewClient() {
        override fun onPageFinished(view: WebView, url: String?) {
            owner.request.send("loaded", JSONObject().put("title", view.title ?: ""))
        }
    }

    companion object {
        private const val PAGE = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>A page of the native demo</title>
<style>
html, body { height: 100%; margin: 0; }
body { display: flex; flex-direction: column; gap: 12px; padding: 20px; box-sizing: border-box; background: #fff8e7; color: #1e1b33; font: 16px sans-serif; }
h1 { margin: 0; font: 700 24px sans-serif; }
p { margin: 0; }
button { align-self: flex-start; font: 600 16px sans-serif; padding: 10px 24px; border: 3px solid #1e1b33; border-radius: 12px; background: #ffc93c; color: #1e1b33; }
input { font: 16px sans-serif; padding: 8px 12px; border: 2px solid #1e1b33; border-radius: 10px; }
</style>
</head>
<body>
<h1>A page of the plugin</h1>
<p>This page lies in a web view that the app places where the node of the view lies, so it scrolls, clips and fades with the GUI around it.</p>
<button id="tap" onclick="demo.tapped()">Tap the page</button>
<input id="note" placeholder="Type here, and the app hears none of these keys">
<p>The keys typed here stay with the page, and the focus moves through the page and back to the GUI.</p>
<p>A drag across this page along the list around it scrolls the list, and a drag along the other axis stays with the page.</p>
</body>
</html>"""

        fun make(request: HaylenViewRequest): HaylenView? {
            if (request.mode() != "layered") {
                request.fail("The view \"page\" shows only in the layered mode, since a web view draws only into the window.")
                return null
            }
            return NativeDemoPageView(request)
        }
    }
}
