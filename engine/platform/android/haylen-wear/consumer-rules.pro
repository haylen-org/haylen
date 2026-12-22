# The activity creates the source of the ambient mode from the name in the meta-data of the manifest, so R8 must keep its class and its constructor in minified app builds.
-keep class dev.haylen.wear.HaylenWearAmbient {
    public <init>();
}
