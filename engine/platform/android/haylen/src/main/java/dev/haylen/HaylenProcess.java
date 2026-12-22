package dev.haylen;

// The state of the library that lives as long as the process, outliving every activity, which the classes of the library keep here, each in the `State` of its own, so the process holds one root, as the native side holds `platform::Process`. It exists from the first use of the library, before the plugins load and before the native library loads.
final class HaylenProcess {
    private static final HaylenProcess current = new HaylenProcess();

    private final HaylenEngine.State engine = new HaylenEngine.State();
    private final HaylenBridge.State bridge = new HaylenBridge.State();
    private final HaylenPlugins.State plugins = new HaylenPlugins.State();
    private final HaylenScreens.State screens = new HaylenScreens.State();
    private final HaylenActivity.State activity = new HaylenActivity.State();
    private final HaylenTextInput.State textInput = new HaylenTextInput.State();
    private final HaylenAccessibilityTree.State accessibilityTree = new HaylenAccessibilityTree.State();
    private final HaylenTurnScreen.State turnScreen = new HaylenTurnScreen.State();
    private final HaylenPointer.State pointer = new HaylenPointer.State();
    private final HaylenAudioSession.State audioSession = new HaylenAudioSession.State();
    private final HaylenBackgroundAudio.State backgroundAudio = new HaylenBackgroundAudio.State();
    private final HaylenBackgroundHolds.State backgroundHolds = new HaylenBackgroundHolds.State();
    private final HaylenRuntimeRequirements.State requirements = new HaylenRuntimeRequirements.State();

    private HaylenProcess() {}

    static HaylenProcess get() {
        return current;
    }

    HaylenEngine.State engine() {
        return engine;
    }

    HaylenBridge.State bridge() {
        return bridge;
    }

    HaylenPlugins.State plugins() {
        return plugins;
    }

    HaylenScreens.State screens() {
        return screens;
    }

    HaylenActivity.State activity() {
        return activity;
    }

    HaylenTextInput.State textInput() {
        return textInput;
    }

    HaylenAccessibilityTree.State accessibilityTree() {
        return accessibilityTree;
    }

    HaylenTurnScreen.State turnScreen() {
        return turnScreen;
    }

    HaylenPointer.State pointer() {
        return pointer;
    }

    HaylenAudioSession.State audioSession() {
        return audioSession;
    }

    HaylenBackgroundAudio.State backgroundAudio() {
        return backgroundAudio;
    }

    HaylenBackgroundHolds.State backgroundHolds() {
        return backgroundHolds;
    }

    HaylenRuntimeRequirements.State requirements() {
        return requirements;
    }
}
