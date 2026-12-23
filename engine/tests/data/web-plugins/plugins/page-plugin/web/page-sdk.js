// Stands for the classic script of an SDK that the page loads for the plugin of the plugin check, with the hash of its content, and counts how many times it ran.
class PageSdk {
    static install() {
        globalThis.pageSdkRuns = (globalThis.pageSdkRuns ?? 0) + 1;
    }
}

PageSdk.install();
