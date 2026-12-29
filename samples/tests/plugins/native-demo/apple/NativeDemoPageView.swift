import Foundation

#if canImport(WebKit)
import WebKit

// The view `page` of the demo, a page of the plugin in a web view, which shows only in the `layered` mode. The page counts the taps on its button and sends each one as the event `tapped`, and sends `loaded` with its title once it loaded. Apple TV has no web view, so the view fails there with the reason.
@MainActor
final class NativeDemoPageView: NSObject, HaylenView, WKScriptMessageHandler, WKNavigationDelegate {
    private static let page = """
        <!doctype html>
        <html lang="en">
        <head>
        <meta charset="utf-8">
        <meta name="viewport" content="width=device-width, initial-scale=1">
        <title>A page of the native demo</title>
        <style>
        html, body { height: 100%; margin: 0; }
        body { display: flex; flex-direction: column; gap: 8px; padding: 12px; box-sizing: border-box; background: #fff8e7; color: #1e1b33; font: 16px -apple-system, sans-serif; }
        h1 { margin: 0; font: 700 20px -apple-system, sans-serif; }
        p { margin: 0; }
        button { align-self: flex-start; font: 600 16px -apple-system, sans-serif; padding: 10px 24px; border: 3px solid #1e1b33; border-radius: 12px; background: #ffc93c; color: #1e1b33; }
        input { font: 16px -apple-system, sans-serif; padding: 8px 12px; border: 2px solid #1e1b33; border-radius: 10px; }
        </style>
        </head>
        <body>
        <h1>A page of the plugin</h1>
        <button id="tap" onclick="window.webkit.messageHandlers.tapped.postMessage(null)">Tap the page</button>
        <input id="note" placeholder="Type here, and the app hears none of these keys">
        <p>This page lies in a web view that the app places where the node of the view lies, so it scrolls, clips and fades with the GUI around it.</p>
        <p>The keys typed here stay with the page, and the tab key moves the focus through the page and back to the GUI.</p>
        <p>A drag across this page along the list around it scrolls the list, and a drag along the other axis stays with the page.</p>
        </body>
        </html>
        """

    private let request: HaylenViewRequest
    private let web: WKWebView
    private var taps = 0

    private init(request: HaylenViewRequest) {
        self.request = request
        web = WKWebView(frame: .zero, configuration: WKWebViewConfiguration())
        super.init()
        web.configuration.userContentController.add(self, name: "tapped")
        web.navigationDelegate = self
        web.loadHTMLString(Self.page, baseURL: nil)
    }

    static func make(_ request: HaylenViewRequest) -> (any HaylenView)? {
        guard request.mode == "layered" else {
            request.fail("The view \"page\" shows only in the layered mode, since a web view draws only into the window.")
            return nil
        }
        return NativeDemoPageView(request: request)
    }

    #if os(macOS)
    var view: NSView {
        web
    }
    #else
    var view: UIView {
        web
    }
    #endif

    func releaseView() {
        web.configuration.userContentController.removeScriptMessageHandler(forName: "tapped")
        web.navigationDelegate = nil
    }

    func userContentController(_ userContentController: WKUserContentController, didReceive message: WKScriptMessage) {
        taps += 1
        request.emit("tapped", data: ["mode": request.mode, "count": taps])
    }

    func webView(_ webView: WKWebView, didFinish navigation: WKNavigation!) {
        request.emit("loaded", data: ["title": webView.title ?? ""])
    }
}
#else
// The view `page` of the demo, which fails on Apple TV, since tvOS has no web view.
@MainActor
enum NativeDemoPageView {
    static func make(_ request: HaylenViewRequest) -> (any HaylenView)? {
        request.fail("Apple TV has no web view, so the view \"page\" shows nothing there.")
        return nil
    }
}
#endif
