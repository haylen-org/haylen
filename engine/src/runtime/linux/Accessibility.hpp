#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "platform/AccessibilityElements.hpp"
#include "runtime/linux/TextOffsets.hpp"
#include "runtime/linux/ToldElements.hpp"

namespace haylen::platform::linux {

// Serves the tree of accessible elements to the screen readers of Linux, such as Orca, over AT-SPI, the protocol of the accessibility bus of D-Bus, which the engine reaches with the GDBus of GIO loaded at run time. The app is an object of the bus with a frame for its window and one for the window of each output on another display, whose children are the elements of the GUIs that show there, each with the interfaces of its role: every element is accessible and a component, the ones with actions take them, sliders and progress bars give their value, the ones with text serve its characters, words, lines and selection, and the fields that take a new text edit it. The method calls of screen readers read the elements that the provider of the contract keeps, and each update tells the assistive technologies only what it changed. The connection, the method calls of screen readers and the events the engine sends all run on the frame thread, in the main context of GLib that the frame iterates. Without GIO or an accessibility bus nothing happens.
class Accessibility final {
  public:
    // Connects to the accessibility bus in the background, embeds the app in its registry and follows whether assistive technologies run.
    void start();

    // Leaves both buses as the process ends, and an answer that is still on its way reaches nothing.
    void stop();

    // Whether an assistive technology runs, as the bus reports, or asked for the elements of the app.
    [[nodiscard]] bool isWanted() const noexcept;

    // Takes the elements after an update and tells the assistive technologies what the update changed.
    void update(const std::shared_ptr<const AccessibilityElements>& source, const AccessibilityElements::Changes& changes);

    // Has screen readers say a text, politely or at once.
    void announce(std::string_view text, bool interrupt);

    // Holds the frame of the window of an output next to the window of the app while the output keeps its window, with the X11 window that shows it, or 0 where the system names none, such as a Wayland window, its size in pixels and the pixels in each of its points.
    void followOutput(std::uint32_t output, unsigned long window, math::Vec2 pixels, float pixelDensity);
    void releaseOutput(std::uint32_t output);

    // Whether the elements of the app are wanted and the output has a window.
    [[nodiscard]] bool isOutputWanted(std::uint32_t output) const noexcept;

    // Takes the elements of the GUIs on an output, in the pixels of its window, and tells the assistive technologies what the update changed.
    void updateOutput(std::uint32_t output, const std::shared_ptr<const AccessibilityElements>& source, const AccessibilityElements::Changes& changes);

    // Tells screen readers that the window gained or lost the focus of the desktop.
    void setActive(bool value);

    // Embeds the accessible tree of a native view in the element of the node of the view, which takes the root of the tree as its one child in the place of the node among the elements of the GUI, as a socket of AT-SPI embeds a plug. The root is the unique name of its connection and the path of its object joined by a colon, as `atk_plug_get_id` of ATK gives it. Throws `std::invalid_argument` for a root without the colon.
    void addPlug(std::uint64_t view, std::string_view root);

    // Takes the accessible tree of a native view out of the element of its node, once the view goes.
    void removePlug(std::uint64_t view);

  private:
    using ReadyCallback = void (*)(void* source, void* result, void* data);
    using MethodCall = void (*)(void* connection, const char* sender, const char* path, const char* interface, const char* method, void* parameters, void* invocation, void* data);
    using GetProperty = void* (*)(void* connection, const char* sender, const char* path, const char* interface, const char* property, void** error, void* data);
    using SetProperty = int (*)(void* connection, const char* sender, const char* path, const char* interface, const char* property, void* value, void** error, void* data);
    using Enumerate = char** (*)(void* connection, const char* sender, const char* path, void* data);
    using Introspect = void** (*)(void* connection, const char* sender, const char* path, const char* node, void* data);
    using Dispatch = const void* (*)(void* connection, const char* sender, const char* path, const char* interface, const char* node, void** out, void* data);
    using SignalCallback = void (*)(void* connection, const char* sender, const char* path, const char* interface, const char* signal, void* parameters, void* data);

    // The tables of GDBus, as `GDBusInterfaceVTable` and `GDBusSubtreeVTable` lay them out.
    struct InterfaceTable {
        MethodCall method = nullptr;
        GetProperty get = nullptr;
        SetProperty set = nullptr;
        std::array<void*, 8> padding{};
    };
    struct SubtreeTable {
        Enumerate enumerate = nullptr;
        Introspect introspect = nullptr;
        Dispatch dispatch = nullptr;
        std::array<void*, 8> padding{};
    };

    // What an asynchronous call of the bus hands its callback. GLib delivers every answer in a later turn of its main context, which outlives the process that asked, such as in the tests that start one after another.
    struct Question {
        Accessibility& asker;
        core::Lifetime lifetime;
    };

    // The root of the accessible tree of a native view on the bus, and the element of the node of the view that embeds it with the output of its window, or 0 while no element shows the view.
    struct Plug {
        std::string name;
        std::string path;
        std::uint64_t socket = 0;
        std::uint32_t output = 0;
    };

    // An object of the app: its application root, the window of the app or of an output, or an element of the GUIs of one of them, where output 0 is the window of the app.
    struct Object {
        enum class Kind : std::uint8_t {
            None,
            Root,
            Window,
            Element,
        };

        Kind kind = Kind::None;
        std::uint64_t id = 0;
        std::uint32_t output = 0;
    };

    // The elements of a window as the last update gave them and as the assistive technologies last heard of them, which the events of the next update compare with, and for the window of an output its X11 window, its size in pixels and the pixels in each of its points.
    struct Frame {
        std::uint32_t output = 0;
        unsigned long window = 0;
        math::Vec2 pixels{};
        float pixelDensity = 1.0F;
        std::shared_ptr<const AccessibilityElements> elements{};
        ToldElements told{};
        std::uint64_t focused = 0;
    };

    static constexpr int kSessionBus = 2;
    static constexpr int kConnectionFlags = 9;
    static constexpr int kDispatchToUnenumerated = 1;
    static constexpr int kTimeoutMilliseconds = 5000;
    static constexpr const char* kPrefix = "/org/a11y/atspi/accessible";
    static constexpr const char* kRootPath = "/org/a11y/atspi/accessible/root";
    static constexpr const char* kWindowPath = "/org/a11y/atspi/accessible/window";
    static constexpr const char* kNullPath = "/org/a11y/atspi/null";
    static constexpr std::string_view kOutputName = "output";
    static constexpr const char* kCachePath = "/org/a11y/atspi/cache";
    static constexpr const char* kCache = "org.a11y.atspi.Cache";
    static constexpr const char* kAccessible = "org.a11y.atspi.Accessible";
    static constexpr const char* kComponent = "org.a11y.atspi.Component";
    static constexpr const char* kAction = "org.a11y.atspi.Action";
    static constexpr const char* kValue = "org.a11y.atspi.Value";
    static constexpr const char* kText = "org.a11y.atspi.Text";
    static constexpr const char* kEditableText = "org.a11y.atspi.EditableText";
    static constexpr const char* kApplication = "org.a11y.atspi.Application";
    static constexpr const char* kObjectEvents = "org.a11y.atspi.Event.Object";
    static constexpr const char* kFocusEvents = "org.a11y.atspi.Event.Focus";
    static constexpr const char* kWindowEvents = "org.a11y.atspi.Event.Window";
    static constexpr const char* kSocket = "org.a11y.atspi.Socket";

    // The roles of elements by the names of AT-SPI, which screen readers read through `GetRoleName`, with a role for every role of the engine in its order.
    class RoleNames final : public core::EnumTable<AccessibilityElement::Role, RoleNames> {
      public:
        static constexpr std::array<Entry, 23> kNames{{{"grouping", Value::Group}, {"label", Value::Text}, {"heading", Value::Heading}, {"image", Value::Image}, {"push button", Value::Button}, {"check box", Value::CheckBox}, {"toggle button", Value::Switch}, {"grouping", Value::RadioGroup}, {"radio button", Value::RadioButton}, {"page tab list", Value::TabList}, {"page tab", Value::Tab}, {"slider", Value::Slider}, {"entry", Value::TextField}, {"combo box", Value::ComboBox}, {"progress bar", Value::ProgressBar}, {"list", Value::List}, {"menu", Value::Menu}, {"menu item", Value::MenuItem}, {"scroll pane", Value::ScrollArea}, {"link", Value::Link}, {"dialog", Value::Dialog}, {"alert", Value::Alert}, {"canvas", Value::PlayArea}}};
    };

    // The roles and states of AT-SPI, as `atspi-constants.h` numbers them.
    static constexpr std::uint32_t kRoleApplication = 75;
    static constexpr std::uint32_t kRoleFrame = 23;
    static constexpr std::array<std::uint32_t, RoleNames::kNames.size()> kRoles{99, 29, 83, 27, 43, 7, 62, 99, 44, 38, 37, 51, 79, 11, 42, 31, 33, 35, 49, 88, 16, 2, 6};
    static constexpr std::uint32_t kStateActive = 1;
    static constexpr std::uint32_t kStateBusy = 3;
    static constexpr std::uint32_t kStateChecked = 4;
    static constexpr std::uint32_t kStateEditable = 7;
    static constexpr std::uint32_t kStateEnabled = 8;
    static constexpr std::uint32_t kStateExpandable = 9;
    static constexpr std::uint32_t kStateExpanded = 10;
    static constexpr std::uint32_t kStateFocusable = 11;
    static constexpr std::uint32_t kStateFocused = 12;
    static constexpr std::uint32_t kStateSelectable = 22;
    static constexpr std::uint32_t kStateSelected = 23;
    static constexpr std::uint32_t kStateSensitive = 24;
    static constexpr std::uint32_t kStateShowing = 25;
    static constexpr std::uint32_t kStateSingleLine = 26;
    static constexpr std::uint32_t kStateVisible = 30;
    static constexpr std::uint32_t kStateSelectableText = 38;
    static constexpr std::uint32_t kStateCheckable = 41;
    static constexpr int kPolite = 1;
    static constexpr int kAssertive = 2;
    static constexpr std::uint32_t kLayerWidget = 3;
    static constexpr std::uint32_t kLayerWindow = 7;

    // The states whose changes the engine announces, by their names in the events of AT-SPI.
    static constexpr std::array<std::pair<std::uint32_t, const char*>, 6> kAnnouncedStates{{{kStateChecked, "checked"}, {kStateSelected, "selected"}, {kStateExpanded, "expanded"}, {kStateBusy, "busy"}, {kStateEnabled, "enabled"}, {kStateSensitive, "sensitive"}}};

    // The actions a screen reader runs through the action interface, by their names.
    static constexpr std::array<std::pair<AccessibilityElement::Action, std::string_view>, 4> kActions{{{AccessibilityElement::Activate, "click"}, {AccessibilityElement::LongPress, "longPress"}, {AccessibilityElement::Increment, "increment"}, {AccessibilityElement::Decrement, "decrement"}}};

    static constexpr const char* kIntrospection = R"xml(<node>
<interface name="org.a11y.atspi.Accessible">
<property name="Name" type="s" access="read"/><property name="Description" type="s" access="read"/><property name="Parent" type="(so)" access="read"/><property name="ChildCount" type="i" access="read"/><property name="Locale" type="s" access="read"/><property name="AccessibleId" type="s" access="read"/><property name="HelpText" type="s" access="read"/>
<method name="GetChildAtIndex"><arg direction="in" name="index" type="i"/><arg direction="out" type="(so)"/></method>
<method name="GetChildren"><arg direction="out" type="a(so)"/></method>
<method name="GetIndexInParent"><arg direction="out" type="i"/></method>
<method name="GetRelationSet"><arg direction="out" type="a(ua(so))"/></method>
<method name="GetRole"><arg direction="out" type="u"/></method>
<method name="GetRoleName"><arg direction="out" type="s"/></method>
<method name="GetLocalizedRoleName"><arg direction="out" type="s"/></method>
<method name="GetState"><arg direction="out" type="au"/></method>
<method name="GetAttributes"><arg direction="out" type="a{ss}"/></method>
<method name="GetApplication"><arg direction="out" type="(so)"/></method>
<method name="GetInterfaces"><arg direction="out" type="as"/></method>
</interface>
<interface name="org.a11y.atspi.Component">
<method name="Contains"><arg direction="in" name="x" type="i"/><arg direction="in" name="y" type="i"/><arg direction="in" name="coordType" type="u"/><arg direction="out" type="b"/></method>
<method name="GetAccessibleAtPoint"><arg direction="in" name="x" type="i"/><arg direction="in" name="y" type="i"/><arg direction="in" name="coordType" type="u"/><arg direction="out" type="(so)"/></method>
<method name="GetExtents"><arg direction="in" name="coordType" type="u"/><arg direction="out" type="(iiii)"/></method>
<method name="GetPosition"><arg direction="in" name="coordType" type="u"/><arg direction="out" type="i"/><arg direction="out" type="i"/></method>
<method name="GetSize"><arg direction="out" type="i"/><arg direction="out" type="i"/></method>
<method name="GetLayer"><arg direction="out" type="u"/></method>
<method name="GetMDIZOrder"><arg direction="out" type="n"/></method>
<method name="GrabFocus"><arg direction="out" type="b"/></method>
<method name="GetAlpha"><arg direction="out" type="d"/></method>
<method name="ScrollTo"><arg direction="in" name="type" type="u"/><arg direction="out" type="b"/></method>
</interface>
<interface name="org.a11y.atspi.Action">
<property name="NActions" type="i" access="read"/>
<method name="GetDescription"><arg direction="in" name="index" type="i"/><arg direction="out" type="s"/></method>
<method name="GetName"><arg direction="in" name="index" type="i"/><arg direction="out" type="s"/></method>
<method name="GetLocalizedName"><arg direction="in" name="index" type="i"/><arg direction="out" type="s"/></method>
<method name="GetKeyBinding"><arg direction="in" name="index" type="i"/><arg direction="out" type="s"/></method>
<method name="GetActions"><arg direction="out" type="a(sss)"/></method>
<method name="DoAction"><arg direction="in" name="index" type="i"/><arg direction="out" type="b"/></method>
</interface>
<interface name="org.a11y.atspi.Value">
<property name="MinimumValue" type="d" access="read"/><property name="MaximumValue" type="d" access="read"/><property name="MinimumIncrement" type="d" access="read"/><property name="CurrentValue" type="d" access="readwrite"/><property name="Text" type="s" access="read"/>
</interface>
<interface name="org.a11y.atspi.Text">
<property name="CharacterCount" type="i" access="read"/><property name="CaretOffset" type="i" access="read"/>
<method name="GetStringAtOffset"><arg direction="in" name="offset" type="i"/><arg direction="in" name="granularity" type="u"/><arg direction="out" type="s"/><arg direction="out" name="startOffset" type="i"/><arg direction="out" name="endOffset" type="i"/></method>
<method name="GetText"><arg direction="in" name="startOffset" type="i"/><arg direction="in" name="endOffset" type="i"/><arg direction="out" type="s"/></method>
<method name="SetCaretOffset"><arg direction="in" name="offset" type="i"/><arg direction="out" type="b"/></method>
<method name="GetTextBeforeOffset"><arg direction="in" name="offset" type="i"/><arg direction="in" name="type" type="u"/><arg direction="out" type="s"/><arg direction="out" name="startOffset" type="i"/><arg direction="out" name="endOffset" type="i"/></method>
<method name="GetTextAtOffset"><arg direction="in" name="offset" type="i"/><arg direction="in" name="type" type="u"/><arg direction="out" type="s"/><arg direction="out" name="startOffset" type="i"/><arg direction="out" name="endOffset" type="i"/></method>
<method name="GetTextAfterOffset"><arg direction="in" name="offset" type="i"/><arg direction="in" name="type" type="u"/><arg direction="out" type="s"/><arg direction="out" name="startOffset" type="i"/><arg direction="out" name="endOffset" type="i"/></method>
<method name="GetCharacterAtOffset"><arg direction="in" name="offset" type="i"/><arg direction="out" type="i"/></method>
<method name="GetAttributeValue"><arg direction="in" name="offset" type="i"/><arg direction="in" name="attributeName" type="s"/><arg direction="out" type="s"/></method>
<method name="GetAttributes"><arg direction="in" name="offset" type="i"/><arg direction="out" type="a{ss}"/><arg direction="out" name="startOffset" type="i"/><arg direction="out" name="endOffset" type="i"/></method>
<method name="GetDefaultAttributes"><arg direction="out" type="a{ss}"/></method>
<method name="GetCharacterExtents"><arg direction="in" name="offset" type="i"/><arg direction="in" name="coordType" type="u"/><arg direction="out" name="x" type="i"/><arg direction="out" name="y" type="i"/><arg direction="out" name="width" type="i"/><arg direction="out" name="height" type="i"/></method>
<method name="GetOffsetAtPoint"><arg direction="in" name="x" type="i"/><arg direction="in" name="y" type="i"/><arg direction="in" name="coordType" type="u"/><arg direction="out" type="i"/></method>
<method name="GetNSelections"><arg direction="out" type="i"/></method>
<method name="GetSelection"><arg direction="in" name="selectionNum" type="i"/><arg direction="out" name="startOffset" type="i"/><arg direction="out" name="endOffset" type="i"/></method>
<method name="AddSelection"><arg direction="in" name="startOffset" type="i"/><arg direction="in" name="endOffset" type="i"/><arg direction="out" type="b"/></method>
<method name="RemoveSelection"><arg direction="in" name="selectionNum" type="i"/><arg direction="out" type="b"/></method>
<method name="SetSelection"><arg direction="in" name="selectionNum" type="i"/><arg direction="in" name="startOffset" type="i"/><arg direction="in" name="endOffset" type="i"/><arg direction="out" type="b"/></method>
<method name="GetRangeExtents"><arg direction="in" name="startOffset" type="i"/><arg direction="in" name="endOffset" type="i"/><arg direction="in" name="coordType" type="u"/><arg direction="out" name="x" type="i"/><arg direction="out" name="y" type="i"/><arg direction="out" name="width" type="i"/><arg direction="out" name="height" type="i"/></method>
<method name="GetBoundedRanges"><arg direction="in" name="x" type="i"/><arg direction="in" name="y" type="i"/><arg direction="in" name="width" type="i"/><arg direction="in" name="height" type="i"/><arg direction="in" name="coordType" type="u"/><arg direction="in" name="xClipType" type="u"/><arg direction="in" name="yClipType" type="u"/><arg direction="out" type="a(iisv)"/></method>
<method name="GetAttributeRun"><arg direction="in" name="offset" type="i"/><arg direction="in" name="includeDefaults" type="b"/><arg direction="out" type="a{ss}"/><arg direction="out" name="startOffset" type="i"/><arg direction="out" name="endOffset" type="i"/></method>
<method name="GetDefaultAttributeSet"><arg direction="out" type="a{ss}"/></method>
<method name="ScrollSubstringTo"><arg direction="in" name="startOffset" type="i"/><arg direction="in" name="endOffset" type="i"/><arg direction="in" name="type" type="u"/><arg direction="out" type="b"/></method>
<method name="ScrollSubstringToPoint"><arg direction="in" name="startOffset" type="i"/><arg direction="in" name="endOffset" type="i"/><arg direction="in" name="type" type="u"/><arg direction="in" name="x" type="i"/><arg direction="in" name="y" type="i"/><arg direction="out" type="b"/></method>
</interface>
<interface name="org.a11y.atspi.EditableText">
<method name="SetTextContents"><arg direction="in" name="newContents" type="s"/><arg direction="out" type="b"/></method>
<method name="InsertText"><arg direction="in" name="position" type="i"/><arg direction="in" name="text" type="s"/><arg direction="in" name="length" type="i"/><arg direction="out" type="b"/></method>
<method name="CopyText"><arg direction="in" name="startPos" type="i"/><arg direction="in" name="endPos" type="i"/></method>
<method name="CutText"><arg direction="in" name="startPos" type="i"/><arg direction="in" name="endPos" type="i"/><arg direction="out" type="b"/></method>
<method name="DeleteText"><arg direction="in" name="startPos" type="i"/><arg direction="in" name="endPos" type="i"/><arg direction="out" type="b"/></method>
<method name="PasteText"><arg direction="in" name="position" type="i"/><arg direction="out" type="b"/></method>
</interface>
<interface name="org.a11y.atspi.Cache">
<method name="GetItems"><arg direction="out" type="a((so)(so)(so)iiassusau)"/></method>
</interface>
<interface name="org.a11y.atspi.Application">
<property name="ToolkitName" type="s" access="read"/><property name="Version" type="s" access="read"/><property name="AtspiVersion" type="s" access="read"/><property name="Id" type="i" access="readwrite"/>
<method name="GetLocale"><arg direction="in" name="lctype" type="u"/><arg direction="out" type="s"/></method>
</interface>
</node>)xml";

    void (*busGet)(int type, void* cancellable, ReadyCallback callback, void* data) = nullptr;
    void* (*busGetFinish)(void* result, void** error) = nullptr;
    void (*call)(void* connection, const char* name, const char* path, const char* interface, const char* method, void* parameters, const char* replyType, int flags, int timeout, void* cancellable, ReadyCallback callback, void* data) = nullptr;
    void* (*callFinish)(void* connection, void* result, void** error) = nullptr;
    void (*connect)(const char* address, int flags, void* observer, void* cancellable, ReadyCallback callback, void* data) = nullptr;
    void* (*connectFinish)(void* result, void** error) = nullptr;
    unsigned int (*registerSubtree)(void* connection, const char* path, const SubtreeTable* table, int flags, void* data, void (*destroy)(void*), void** error) = nullptr;
    int (*unregisterSubtree)(void* connection, unsigned int registration) = nullptr;
    unsigned int (*registerObject)(void* connection, const char* path, void* interface, const InterfaceTable* table, void* data, void (*destroy)(void*), void** error) = nullptr;
    int (*unregisterObject)(void* connection, unsigned int registration) = nullptr;
    int (*emitSignal)(void* connection, const char* destination, const char* path, const char* interface, const char* signal, void* parameters, void** error) = nullptr;
    unsigned int (*subscribe)(void* connection, const char* sender, const char* interface, const char* member, const char* path, const char* argument, int flags, SignalCallback callback, void* data, void (*release)(void*)) = nullptr;
    void (*unsubscribe)(void* connection, unsigned int subscription) = nullptr;
    void (*unrefObject)(void* object) = nullptr;
    const char* (*getUniqueName)(void* connection) = nullptr;
    void (*returnValue)(void* invocation, void* value) = nullptr;
    void (*returnError)(void* invocation, const char* name, const char* message) = nullptr;
    void* (*parseNode)(const char* xml, void** error) = nullptr;
    void (*unrefNode)(void* node) = nullptr;
    void* (*lookupInterface)(void* node, const char* name) = nullptr;
    void* (*refInterface)(void* info) = nullptr;
    void* (*newVariant)(const char* format, ...) = nullptr;
    void (*unpack)(void* variant, const char* format, ...) = nullptr;
    void* (*getChild)(void* variant, std::size_t index) = nullptr;
    std::size_t (*countChildren)(void* variant) = nullptr;
    const char* (*getString)(void* variant, std::size_t* length) = nullptr;
    int (*getBoolean)(void* variant) = nullptr;
    void* (*getInner)(void* variant) = nullptr;
    void (*unref)(void* variant) = nullptr;
    void* (*newBuilder)(const char* type) = nullptr;
    void (*addToBuilder)(void* builder, const char* format, ...) = nullptr;
    void* (*endBuilder)(void* builder) = nullptr;
    void (*unrefBuilder)(void* builder) = nullptr;
    void* (*allocateZeroed)(std::size_t size) = nullptr;

    static const InterfaceTable kInterfaceTable;
    static const InterfaceTable kCacheTable;
    static const SubtreeTable kSubtreeTable;

    core::LifetimeSource serving;
    void* session = nullptr;
    void* bus = nullptr;
    void* node = nullptr;
    unsigned int statusSubscription = 0;
    unsigned int subtree = 0;
    unsigned int cache = 0;
    std::string uniqueName;
    std::string parentName;
    std::string parentPath = kNullPath;
    bool enabled = false;
    bool screenReader = false;
    bool asked = false;
    bool active = false;
    int applicationId = 0;
    Frame app;
    std::vector<Frame> outputs;
    // The accessible trees of the native views, by the number of their view.
    std::unordered_map<std::uint64_t, Plug> plugs;

    [[nodiscard]] bool load(void* library);

    // The data of an asynchronous call, which its callback takes back with `takeAsker`, null once the accessibility stopped.
    [[nodiscard]] void* ask();
    [[nodiscard]] static Accessibility* takeAsker(void* data);

    static void sessionReady(void* source, void* result, void* data);
    static void statusRead(void* source, void* result, void* data);
    static void statusChanged(void* connection, const char* sender, const char* path, const char* interface, const char* signal, void* parameters, void* data);
    void applyStatus(void* entries);
    static void addressRead(void* source, void* result, void* data);
    static void busReady(void* source, void* result, void* data);
    static void embedded(void* source, void* result, void* data);

    static char** enumerate(void* connection, const char* sender, const char* path, void* data);
    static void** introspect(void* connection, const char* sender, const char* path, const char* node, void* data);
    static const void* dispatch(void* connection, const char* sender, const char* path, const char* interface, const char* node, void** out, void* data);
    static void answerCache(void* connection, const char* sender, const char* path, const char* interface, const char* method, void* parameters, void* invocation, void* data);
    static void answer(void* connection, const char* sender, const char* path, const char* interface, const char* method, void* parameters, void* invocation, void* data);
    static void* readProperty(void* connection, const char* sender, const char* path, const char* interface, const char* property, void** error, void* data);
    static int writeProperty(void* connection, const char* sender, const char* path, const char* interface, const char* property, void* value, void** error, void* data);

    void openSession(void* result);
    void readStatus(void* source, void* result);
    void changeStatus(void* parameters);
    void openBus(void* source, void* result);
    void serve(void* result);
    void readParent(void* source, void* result);
    [[nodiscard]] char** listNodes() const;
    [[nodiscard]] void** listInterfaces(const char* name) const;
    [[nodiscard]] const void* findTable(const char* interface, const char* name, void** out);
    void answerItems(void* invocation) const;
    void answerCall(const char* path, const char* interface, const char* method, void* parameters, void* invocation);
    [[nodiscard]] void* readValue(const char* path, const char* interface, const char* property) const;
    [[nodiscard]] int writeValue(const char* path, const char* interface, const char* property, void* value);

    void update(Frame& frame, const std::shared_ptr<const AccessibilityElements>& source, const AccessibilityElements::Changes& changes);
    [[nodiscard]] const Frame* findFrame(std::uint32_t output) const noexcept;
    [[nodiscard]] std::vector<Object> getWindows() const;
    [[nodiscard]] Object findObject(const char* path) const;
    [[nodiscard]] static std::optional<std::uint64_t> readId(std::string_view text) noexcept;
    [[nodiscard]] std::optional<AccessibilityElement> findElement(const Object& object) const;
    [[nodiscard]] std::optional<math::Rect2D> getScreenBounds(const Object& object) const;
    [[nodiscard]] static math::Vec2 getFramebufferSize(const Frame& frame) noexcept;
    [[nodiscard]] static float getScale(const Frame& frame) noexcept;
    [[nodiscard]] static math::Vec2 getOrigin(const Frame& frame);
    [[nodiscard]] std::string getPath(const Object& object) const;
    [[nodiscard]] void* newReference(const Object& object) const;
    [[nodiscard]] Object getParent(const Object& object) const;
    [[nodiscard]] std::vector<std::uint64_t> getChildren(const Object& object) const;
    [[nodiscard]] const Plug* findPlug(const Object& object) const;
    [[nodiscard]] void* newReference(const Plug& plug) const;
    void embedPlugs();
    void findSockets(const Frame& frame, std::unordered_map<std::uint64_t, Object>& sockets) const;
    [[nodiscard]] std::vector<const char*> getInterfaces(const Object& object) const;
    [[nodiscard]] std::string getName(const Object& object) const;
    [[nodiscard]] std::string getDescription(const Object& object) const;
    [[nodiscard]] static std::string getDescription(const AccessibilityElement& element);
    [[nodiscard]] std::uint32_t getRole(const Object& object) const;
    [[nodiscard]] std::string_view getRoleName(const Object& object) const;
    [[nodiscard]] std::string getLocalizedRoleName(const Object& object) const;
    [[nodiscard]] std::array<std::uint32_t, 2> getStates(const Object& object) const;
    [[nodiscard]] static std::array<std::uint32_t, 2> getStates(const AccessibilityElement& element, bool focused);
    [[nodiscard]] math::Rect2D getBounds(const Object& object, std::uint32_t coordinates) const;
    [[nodiscard]] Object findAt(const Object& object, math::Vec2 point) const;
    [[nodiscard]] static std::vector<AccessibilityElement::Action> getActions(const AccessibilityElement& element);
    [[nodiscard]] static bool hasValue(const AccessibilityElement& element) noexcept;
    [[nodiscard]] static double readNumber(std::string_view text) noexcept;

    void answerAccessible(const Object& object, const char* method, void* parameters, void* invocation);
    void answerComponent(const Object& object, const char* method, void* parameters, void* invocation);
    void answerAction(const Object& object, const char* method, void* parameters, void* invocation);
    void answerText(const Object& object, const char* method, void* parameters, void* invocation);
    void answerTextUnit(const TextOffsets& content, std::string_view method, void* parameters, void* invocation);
    void answerSelection(const Object& object, const AccessibilityElement& element, std::string_view method, void* parameters, void* invocation);
    void answerEditableText(const Object& object, const char* method, void* parameters, void* invocation);
    void perform(const Object& object, AccessibilityElement::Action action);
    [[nodiscard]] bool scrollIntoView(const Object& object);
    void performText(const Object& object, AccessibilityElement::Action action, std::uint32_t first, std::uint32_t last, std::string replacement);
    [[nodiscard]] void* newRectangle(const math::Rect2D& area) const;
    [[nodiscard]] void* newEmptyList(const char* type) const;

    void emit(const Object& object, const char* interface, const char* signal, const char* detail, int first, int second, void* data);
    void announceChild(const Frame& frame, const ToldElements::ChildChange& change);
    void announceProperties(const Frame& frame, const AccessibilityElement& before, const AccessibilityElement& after);
    void announceText(const Object& object, const AccessibilityElement& before, const AccessibilityElement& after);
    void announceFocus(const Frame& frame, std::uint64_t focusedBefore);
};

} // namespace haylen::platform::linux
