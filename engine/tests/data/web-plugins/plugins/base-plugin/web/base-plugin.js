// Web part of the plugin that the plugin of the plugin check depends on, which that plugin imports as "haylen-plugin:base-plugin". Both share one instance of this module, so the count of its calls is the same for them.
export class BasePlugin {
    static calls = 0;

    static describe(text) {
        BasePlugin.calls += 1;
        return text + ", as the web module of base-plugin wrote it for the call " + BasePlugin.calls + ".";
    }

    static load() {}
}

export default function load(context) {
    return BasePlugin.load(context);
}
