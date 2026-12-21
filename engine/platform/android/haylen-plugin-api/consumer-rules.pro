# The `haylen` library creates plugins by the class names that `haylen-plugins.json` lists, so their classes and constructors keep their names.
-keep class * extends dev.haylen.plugin.HaylenPlugin {
    public <init>();
}
