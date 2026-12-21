package dev.haylen.plugin;

// Tells what the app holds: the permissions, components and meta-data of its merged manifest, the classes of its build and the links it opens. An app may leave out what a plugin needs, so a plugin checks what it needs before it calls a system API that needs it, and a missing requirement logs once what is missing and how to add it and fails the call with the code `unsupported` instead of crashing the app. Every method runs on any thread.
public interface HaylenRequirements {
    // What a feature needs from the app, with the file that adds it and the snippet that the file takes.
    final class Requirement {
        // What kind of thing a requirement names, with the name of the kind that the data of a failure gives.
        public enum Kind {
            PERMISSION("permission"),
            CLASS("class"),
            META_DATA("metaData"),
            ACTIVITY("activity"),
            SERVICE("service"),
            PROVIDER("provider"),
            URL_SCHEME("urlScheme");

            private final String label;

            Kind(String label) {
                this.label = label;
            }

            public String label() {
                return label;
            }
        }

        private static final String APP_MANIFEST = "haylen.json";
        private static final String MODULE_MANIFEST = "src/main/AndroidManifest.xml";
        private static final String BUILD_SCRIPT = "build.gradle.kts";

        private final Kind kind;
        private final String name;
        private final String description;
        private final String file;
        private final String snippet;
        private final String instructions;

        private Requirement(Kind kind, String name, String description, String file, String snippet, String instructions) {
            this.kind = kind;
            this.name = name;
            this.description = description;
            this.file = file;
            this.snippet = snippet;
            this.instructions = instructions;
        }

        // A permission that the merged manifest declares, which the app adds in `platforms.android.manifest.permissions` of `haylen.json` when no library brings it. A normal permission, such as `VIBRATE`, is granted exactly when it is declared, while a dangerous one still needs the person to grant it.
        public static Requirement permission(String name) {
            String snippet = "{\"platforms\": {\"android\": {\"manifest\": {\"permissions\": [\"" + name + "\"]}}}}";
            String instructions = "Add \"" + snippet + "\" to \"" + APP_MANIFEST + "\", and leave the permission out of \"platforms.android.manifest.removedPermissions\".";
            return new Requirement(Kind.PERMISSION, name, "the permission \"" + name + "\"", APP_MANIFEST, snippet, instructions);
        }

        // A class of the build, which a dependency of the Android module of the plugin brings.
        public static Requirement className(String name, String dependency) {
            return module(Kind.CLASS, name, "the class \"" + name + "\"", BUILD_SCRIPT, "implementation(\"" + dependency + "\")");
        }

        // A meta-data entry of the application, with the value it takes.
        public static Requirement metaData(String name, String value) {
            return module(Kind.META_DATA, name, "the meta-data \"" + name + "\"", MODULE_MANIFEST, "<meta-data android:name=\"" + name + "\" android:value=\"" + value + "\" />");
        }

        public static Requirement activity(String className) {
            return module(Kind.ACTIVITY, className, "the activity \"" + className + "\"", MODULE_MANIFEST, "<activity android:name=\"" + className + "\" android:exported=\"false\" />");
        }

        public static Requirement service(String className) {
            return module(Kind.SERVICE, className, "the service \"" + className + "\"", MODULE_MANIFEST, "<service android:name=\"" + className + "\" android:exported=\"false\" />");
        }

        // A content provider with the authority, which the class implements.
        public static Requirement provider(String authority, String className) {
            return module(Kind.PROVIDER, authority, "a provider with the authority \"" + authority + "\"", MODULE_MANIFEST, "<provider android:name=\"" + className + "\" android:authorities=\"" + authority + "\" android:exported=\"false\" />");
        }

        // Links with the scheme that open the app, which reach its plugins through the link intent of their context once a `urlScheme` contribution of the `plugin.json` of a plugin declares the scheme.
        public static Requirement urlScheme(String scheme) {
            String snippet = "{\"type\": \"urlScheme\", \"platforms\": [\"android\"], \"scheme\": \"" + scheme + "\"}";
            String instructions = "Add the contribution \"" + snippet + "\" to the \"contributions\" of \"plugin.json\" of the plugin.";
            return new Requirement(Kind.URL_SCHEME, scheme, "an activity that opens the links with the scheme \"" + scheme + "\"", "plugin.json", snippet, instructions);
        }

        // What only the Android module of a plugin brings, with a file relative to the module.
        private static Requirement module(Kind kind, String name, String description, String file, String snippet) {
            String instructions = "Add \"" + snippet + "\" to \"" + file + "\" of the Android module of the plugin.";
            return new Requirement(kind, name, description, file, snippet, instructions);
        }

        public Kind kind() {
            return kind;
        }

        // The permission, the class, the meta-data, the component, the authority or the scheme.
        public String name() {
            return name;
        }

        // What the requirement is, inside a sentence, such as `the permission "android.permission.CAMERA"`.
        public String description() {
            return description;
        }

        // The file that adds the requirement: `haylen.json` of the app, or a file of the Android module of the plugin, relative to the module.
        public String file() {
            return file;
        }

        public String snippet() {
            return snippet;
        }

        // The sentence that tells how to add the requirement.
        public String instructions() {
            return instructions;
        }
    }

    // Whether the merged manifest declares the permission.
    boolean hasPermission(String name);

    // Whether the app holds the permission now, which a dangerous permission gets once the person grants it.
    boolean isGranted(String name);

    // Whether the build of the app has the class, which R8 may have removed or a dependency may lack.
    boolean hasClass(String name);

    boolean hasMetaData(String name);

    boolean hasActivity(String className);

    boolean hasService(String className);

    boolean hasProvider(String authority);

    // Whether an activity of the app opens links with the scheme.
    boolean handlesScheme(String scheme);

    // Throws a `HaylenFailure` with the code `unsupported` when the app lacks any of the requirements, whose data lists each missing one in `missing` as `{kind, name, file, snippet}`, and logs each missing one once.
    void require(Requirement... requirements) throws HaylenFailure;
}
