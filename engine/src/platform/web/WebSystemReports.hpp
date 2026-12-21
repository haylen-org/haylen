#pragma once

namespace haylen::platform {

// What the page reports of the system when the runtime starts and whenever it changes: the network, the color scheme, the languages, the battery, the time zone and the accessibility preferences. The page follows the browser itself, in the `HaylenDevice` of `platform/web/haylen-page.js`, so these only turn its values into the reports of the process, which hold the state.
class WebSystemReports final {
  public:
    static void reportNetwork(bool online);
    static void reportTheme(bool dark);
    static void reportTimeZone(const char* zone);

    // The page reports the languages of the browser as a JSON list of language tags, and a list that the engine cannot read fails the call with a sentence that says why.
    static void reportLanguages(const char* json);

    // A full battery on mains power does not charge, as on the other platforms.
    static void reportBattery(double level, bool charging, bool full);

    // The forced colors are a JSON array of the eight system colors as `0xRRGGBBAA` numbers in the order of `SystemColors::Role`, or an empty text while the browser forces no colors.
    static void reportAccessibility(double textScale, bool reducedMotion, bool highContrast, bool reducedTransparency, const char* forcedColors);
};

} // namespace haylen::platform
