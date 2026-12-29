package dev.haylen;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertFalse;
import static org.junit.Assert.assertNotNull;
import static org.junit.Assert.assertNull;
import static org.junit.Assert.assertTrue;

import android.app.Instrumentation;
import android.content.Context;
import android.graphics.Rect;
import android.os.SystemClock;
import android.view.View;
import android.view.ViewGroup;
import android.view.accessibility.AccessibilityEvent;
import android.view.accessibility.AccessibilityManager;
import android.view.accessibility.AccessibilityNodeInfo;
import android.widget.FrameLayout;
import androidx.core.view.accessibility.AccessibilityNodeInfoCompat;
import androidx.customview.widget.ExploreByTouchHelper;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;
import androidx.core.view.ViewCompat;
import java.io.ByteArrayOutputStream;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.atomic.AtomicReference;
import java.util.function.Predicate;
import org.junit.After;
import org.junit.Before;
import org.junit.BeforeClass;
import org.junit.Test;
import org.junit.runner.RunWith;

@RunWith(AndroidJUnit4.class)
public class HaylenAccessibilityTreeTest {
    private final Instrumentation instrumentation = InstrumentationRegistry.getInstrumentation();
    private View view;
    // The element that holds the focus of the UI in the next update.
    private long focused;
    private HaylenAccessibilityTree tree;

    // The tree tells the engine library that a service reads it, so the library that holds its natives loads first.
    @BeforeClass
    public static void loadLibrary() {
        System.loadLibrary("haylen-android-tests");
    }

    @Before
    public void attach() {
        instrumentation.runOnMainSync(() -> {
            view = new SurfaceStandIn(instrumentation.getTargetContext());
            tree = HaylenAccessibilityTree.attach(view);
        });
    }

    @After
    public void detach() {
        instrumentation.runOnMainSync(() -> tree.detach());
    }

    // The engine has no action that collapses an element, so an expanded element tells its state and offers no collapse that would fail.
    @Test
    public void reportsAnExpandedElementWithoutACollapseAction() {
        replace(button(7, 0, "Options", 0, 16));

        AccessibilityNodeInfoCompat node = node(virtualViewOf("Options"));
        assertNotNull(node);
        assertEquals(AccessibilityNodeInfoCompat.EXPANDED_STATE_FULL, node.getExpandedState());
        assertFalse(node.getActionList().contains(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_COLLAPSE));
    }

    // A node that a service holds, such as the button that a UI test found, describes its element while elements before it come and go, as the node of a view does, and once its element leaves the tree the node is gone instead of describing the element that took its place.
    @Test
    public void keepsTheNodeOfAnElementWhileElementsBeforeItComeAndGo() {
        replace(button(7, 1, "Start the camera", 0, 0), button(8, 2, "Start the front camera", 60, 0));
        int camera = virtualViewOf("Start the camera");

        change(new long[0], button(5, 0, "Checks", 0, 0), button(7, 1, "Start the camera", 60, 0), button(8, 2, "Start the front camera", 120, 0));
        AccessibilityNodeInfoCompat moved = node(camera);
        assertNotNull(moved);
        assertEquals("Start the camera", moved.getContentDescription().toString());
        assertEquals(60, boundsOf(moved).top);

        change(new long[] {7}, button(8, 2, "Start the front camera", 60, 0));
        assertNull(node(camera));
    }

    // A menu reads as the list of a popup menu of Android, an area that scrolls as a scroll view and a link as a text that activates.
    @Test
    public void describesMenusScrollAreasAndLinksWithTheClassesOfAndroid() {
        replace(element(1, 0, 0, "menu", "File", 0, 0, 200, 40, 0, false), element(2, 0, 1, "scrollArea", "Messages", 0, 60, 200, 40, 0, false), element(3, 0, 2, "link", "Terms", 0, 120, 200, 40, 0, false));

        assertEquals("android.widget.ListView", node(virtualViewOf("File")).getClassName().toString());
        assertEquals("android.widget.ScrollView", node(virtualViewOf("Messages")).getClassName().toString());
        AccessibilityNodeInfoCompat terms = node(virtualViewOf("Terms"));
        assertEquals("android.widget.TextView", terms.getClassName().toString());
        assertTrue(terms.isClickable());
    }

    // An element keeps its bounds in the content of its parent, so a window that moves takes its button along on the surface, for the node and for a touch, while the engine hands only the window.
    @Test
    public void movesTheChildrenOfAnElementThatMovesWithoutHandingThem() {
        replace(element(1, 0, 0, "group", "", 0, 100, 300, 300, 0, false), element(2, 1, 0, "button", "Play", 10, 20, 200, 40, 0, false));
        int play = virtualViewOf("Play");
        assertEquals(new Rect(10, 120, 210, 160), boundsOf(node(play)));

        change(new long[0], element(1, 0, 0, "group", "", 50, 200, 300, 300, 0, false));
        assertEquals(new Rect(60, 220, 260, 260), boundsOf(node(play)));
        assertEquals(play, virtualViewAt(100, 240));
        assertEquals(ExploreByTouchHelper.INVALID_ID, virtualViewAt(100, 140));
    }

    // An area that clips its children shows a child that scrolled out of it as a line on its edge, which a touch never finds.
    @Test
    public void cutsAChildThatScrollsOutOfItsAreaToALineOnTheEdge() {
        replace(element(1, 0, 0, "scrollArea", "", 0, 100, 200, 100, 0, true), element(2, 1, 0, "button", "Send", 0, 0, 200, 40, 0, false));
        int send = virtualViewOf("Send");

        change(new long[0], element(1, 0, 0, "scrollArea", "", 0, 100, 200, 100, 50, true));
        assertEquals(new Rect(0, 100, 200, 100), boundsOf(node(send)));
        assertEquals(ExploreByTouchHelper.INVALID_ID, virtualViewAt(100, 110));
    }

    // A service that looks for what scrolls a row goes up from its node, so a row belongs to the node of its list and not to the surface, which a list without a name is part of too, and the list offers the page that its content goes on to.
    @Test
    public void holdsTheRowsOfAnAreaThatScrollsInsideItsNode() {
        Given list = element(1, 0, 0, "scrollArea", "", 0, 100, 200, 100, 0, true).actions(1 << 8);
        Given row = element(2, 1, 0, "text", "First", 0, 0, 200, 40, 0, false).actions(1 << 7);
        replace(list, row, button(3, 1, "Send", 0, 0));

        AccessibilityNodeInfoCompat around = node(findVirtualView("No node of the tree scrolls.", AccessibilityNodeInfoCompat::isScrollable));
        assertEquals(1, around.getChildCount());
        assertTrue(around.getActionList().contains(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_SCROLL_FORWARD));
        assertFalse(around.getActionList().contains(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_SCROLL_BACKWARD));

        AccessibilityNodeInfoCompat first = node(virtualViewOf("First"));
        assertTrue(first.getActionList().contains(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_SHOW_ON_SCREEN));
        assertEquals(2, node(ExploreByTouchHelper.HOST_ID).getChildCount());
    }

    // A list tells all its items and each row its place, as the lists of Android do, so TalkBack says where the person stands in a list that holds only the rows around its view.
    @Test
    public void tellsTheCountOfAListAndThePlaceOfARow() {
        Given list = element(1, 0, 0, "scrollArea", "Songs", 0, 0, 200, 100, 0, true);
        list.itemCount = 200;
        Given row = element(2, 1, 0, "button", "Third", 0, 0, 200, 40, 0, false);
        row.itemPlace = 3;
        replace(list, row);

        assertEquals(200, node(virtualViewOf("Songs")).getCollectionInfo().getRowCount());
        assertEquals(1, node(virtualViewOf("Songs")).getCollectionInfo().getColumnCount());
        assertEquals(2, node(virtualViewOf("Third")).getCollectionItemInfo().getRowIndex());
    }

    // A live element is a live region of Android, which services say when its text changes.
    @Test
    public void describesALiveElementAsALiveRegion() {
        replace(new Given(4, 0, "text", "Score").live(2));

        AccessibilityNodeInfoCompat node = node(virtualViewOf("Score"));
        assertEquals(ViewCompat.ACCESSIBILITY_LIVE_REGION_ASSERTIVE, node.getLiveRegion());
    }

    // A field that takes a selection tells it in UTF-16 units of its text, where a character beyond the basic plane takes two, and offers the moves through its characters, words and lines and the setting of its text.
    @Test
    public void describesTheTextOfAFieldInTheUnitsOfAndroid() {
        Given field = new Given(5, 0, "textField", "Name").value("Hi \uD83D\uDE00 there", new int[] {0, 1, 2, 3, 5, 6, 7, 8, 9, 10}).actions(1 << 4 | 1 << 5);
        field.wordStarts = new int[] {0, 3, 5};
        field.lineStarts = new int[] {0};
        field.selectionStart = 4;
        field.selectionEnd = 6;
        replace(field);

        AccessibilityNodeInfoCompat node = node(virtualViewOfText("Hi \uD83D\uDE00 there"));
        assertEquals(5, node.getTextSelectionStart());
        assertEquals(7, node.getTextSelectionEnd());
        assertTrue(node.isEditable());
        int granularities = AccessibilityNodeInfoCompat.MOVEMENT_GRANULARITY_CHARACTER | AccessibilityNodeInfoCompat.MOVEMENT_GRANULARITY_WORD | AccessibilityNodeInfoCompat.MOVEMENT_GRANULARITY_LINE;
        assertEquals(granularities, node.getMovementGranularities());
        assertTrue(node.getActionList().contains(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_SET_SELECTION));
        assertTrue(node.getActionList().contains(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_SET_TEXT));
    }

    // The surface takes the keys of the app without being a control, so a screen reader stops at the texts inside it instead of reading them as a part of it.
    @Test
    public void describesTheSurfaceAsNoControlOfItsOwn() {
        instrumentation.runOnMainSync(() -> view.setFocusable(true));
        replace(element(1, 0, 0, "text", "Beside the list of the system", 0, 0, 200, 40, 0, false));

        assertFalse(node(ExploreByTouchHelper.HOST_ID).isFocusable());
    }

    // A screen reader follows the control that tells that it took the focus. A control that lost the focus tells a change of itself alone, as a view of Android does, since a reader that followed it would move the focus of the UI back to it, and the two would never rest.
    @Test
    public void tellsOnlyTheControlThatTookTheFocusAsFocused() {
        turnServicesOn();
        List<String> told = new ArrayList<>();
        instrumentation.runOnMainSync(() -> listenTo(told));
        focused = 7;
        replace(button(7, 0, "Play", 0, 0), button(8, 1, "Options", 60, 0));
        told.clear();

        focused = 8;
        change(new long[0]);
        assertEquals(List.of("TYPE_WINDOW_CONTENT_CHANGED Play", "TYPE_VIEW_FOCUSED Options"), told);
    }

    // A person leaves a native view with the directional pad: the UI moves its focus to a control first and the surface takes the input focus from the view afterwards, without another update of the elements.
    @Test
    public void tellsTheFocusedControlOnceTheSurfaceHasTheInputFocusBack() {
        turnServicesOn();
        List<String> told = new ArrayList<>();
        instrumentation.runOnMainSync(() -> {
            listenTo(told);
            View nativeView = new View(instrumentation.getTargetContext());
            nativeView.setFocusable(true);
            nativeView.setFocusableInTouchMode(true);
            ((ViewGroup) view.getParent()).addView(nativeView);
            nativeView.layout(0, 0, 100, 100);
            assertTrue(nativeView.requestFocus());
        });

        focused = 8;
        replace(button(7, 0, "Play", 0, 0), button(8, 1, "Options", 60, 0));
        assertFalse(node(virtualViewOf("Options")).isFocused());

        told.clear();
        instrumentation.runOnMainSync(() -> assertTrue(view.requestFocus()));
        assertTrue(node(virtualViewOf("Options")).isFocused());
        assertTrue(told.contains("TYPE_VIEW_FOCUSED Options"));
    }

    // A view that tells its node whether it takes the focus, as every view does once a window holds it, which no test here has.
    private static final class SurfaceStandIn extends View {
        SurfaceStandIn(Context context) {
            super(context);
        }

        @Override
        public void onInitializeAccessibilityNodeInfo(AccessibilityNodeInfo node) {
            node.setFocusable(isFocusable());
            super.onInitializeAccessibilityNodeInfo(node);
        }
    }

    // A view tells its events only while a service runs, which the test runner is once it connected and Android told this process.
    private void turnServicesOn() {
        instrumentation.getUiAutomation();
        AccessibilityManager manager = instrumentation.getTargetContext().getSystemService(AccessibilityManager.class);
        long deadline = SystemClock.uptimeMillis() + 10_000;
        while (!manager.isEnabled() && SystemClock.uptimeMillis() < deadline) {
            SystemClock.sleep(20);
        }

        assertTrue("Android turned no accessibility service on.", manager.isEnabled());
    }

    // Puts the view under a parent that keeps the events of its elements, and gives it the input focus, as the surface of the app has it.
    private void listenTo(List<String> told) {
        ViewGroup parent = new FrameLayout(instrumentation.getTargetContext()) {
            @Override
            public boolean requestSendAccessibilityEvent(View child, AccessibilityEvent event) {
                told.add(AccessibilityEvent.eventTypeToString(event.getEventType()) + " " + event.getContentDescription());
                return true;
            }
        };
        view.setFocusable(true);
        view.setFocusableInTouchMode(true);
        parent.addView(view);
        view.layout(0, 0, 200, 200);
        assertTrue(view.requestFocus());
    }

    // An element as a test gives it, which the records of the engine carry.
    private static final class Given {
        static final String[] ROLES = {"group", "text", "heading", "image", "button", "checkBox", "switch", "radioGroup", "radioButton", "tabList", "tab", "slider", "textField", "comboBox", "progressBar", "list", "menu", "menuItem", "scrollArea", "link", "dialog", "alert", "playArea"};
        final long id;
        final long parent;
        final String role;
        final String label;
        int order;
        float[] bounds = {0, 0, 200, 40};
        float offsetY;
        boolean clipsChildren;
        int states;
        int actions;
        int live;
        String value = "";
        int[] characterStarts = new int[0];
        int[] wordStarts = new int[0];
        int[] lineStarts = new int[0];
        int selectionStart;
        int selectionEnd;
        int itemCount;
        int itemPlace;

        Given(long id, long parent, String role, String label) {
            this.id = id;
            this.parent = parent;
            this.role = role;
            this.label = label;
        }

        Given live(int setting) {
            live = setting;
            return this;
        }

        Given actions(int bits) {
            actions = bits;
            return this;
        }

        Given value(String text, int[] starts) {
            value = text;
            characterStarts = starts;
            return this;
        }

        int roleIndex() {
            return List.of(ROLES).indexOf(role);
        }
    }

    private static Given button(long id, int order, String label, int top, int states) {
        Given button = new Given(id, 0, "button", label).actions(2);
        button.order = order;
        button.bounds = new float[] {0, top, 200, 40};
        button.states = states;
        return button;
    }

    private static Given element(long id, long parent, int order, String role, String label, int x, int y, int width, int height, int offsetY, boolean clipsChildren) {
        Given element = new Given(id, parent, role, label).actions(role.equals("button") || role.equals("link") ? 2 : 0);
        element.order = order;
        element.bounds = new float[] {x, y, width, height};
        element.offsetY = offsetY;
        element.clipsChildren = clipsChildren;
        return element;
    }

    // The tree outlives the activity, so every test starts with an update that replaces it.
    private void replace(Given... elements) {
        update(true, new long[0], elements);
    }

    private void change(long[] removed, Given... elements) {
        update(false, removed, elements);
    }

    // Writes the records of an update in the little-endian order of the engine.
    private void update(boolean replaces, long[] removed, Given... elements) {
        ByteArrayOutputStream records = new ByteArrayOutputStream();
        write(records, 1, replaces ? 1 : 0);
        write(records, 8, focused);
        write(records, 4, removed.length);
        for (long id : removed) {
            write(records, 8, id);
        }

        write(records, 4, elements.length);
        for (Given element : elements) {
            write(records, 8, element.id);
            write(records, 8, element.parent);
            write(records, 4, element.order);
            for (float number : new float[] {element.bounds[0], element.bounds[1], element.bounds[2], element.bounds[3], 0, element.offsetY}) {
                write(records, 4, Float.floatToIntBits(number));
            }

            for (int small : new int[] {element.roleIndex(), element.live, element.clipsChildren ? 1 : 0}) {
                write(records, 1, small);
            }

            write(records, 2, element.states);
            write(records, 2, element.actions);

            write(records, 8, 0);
            for (String text : new String[] {"", element.label, element.value, ""}) {
                byte[] bytes = text.getBytes(StandardCharsets.UTF_8);
                write(records, 4, bytes.length);
                records.writeBytes(bytes);
            }

            for (int[] places : new int[][] {element.characterStarts, element.wordStarts, element.lineStarts}) {
                write(records, 4, places.length);
                for (int place : places) {
                    write(records, 4, place);
                }
            }

            write(records, 4, element.selectionStart);
            write(records, 4, element.selectionEnd);
            write(records, 4, element.itemCount);
            write(records, 4, element.itemPlace);
        }

        HaylenAccessibilityTree.update(records.toByteArray());
        instrumentation.waitForIdleSync();
    }

    private static void write(ByteArrayOutputStream records, int size, long value) {
        records.write(ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putLong(value).array(), 0, size);
    }

    private int virtualViewOf(String label) {
        return findVirtualView("No node of the tree reads \"" + label + "\".", node -> label.contentEquals(node.getContentDescription()));
    }

    private int virtualViewOfText(String text) {
        return findVirtualView("No node of the tree holds the text \"" + text + "\".", node -> text.contentEquals(node.getText()));
    }

    private int findVirtualView(String missing, Predicate<AccessibilityNodeInfoCompat> matches) {
        AtomicReference<Integer> found = new AtomicReference<>();
        instrumentation.runOnMainSync(() -> {
            List<Integer> ids = new ArrayList<>();
            tree.getVisibleVirtualViews(ids);
            for (int id : ids) {
                AccessibilityNodeInfoCompat node = tree.getAccessibilityNodeProvider(view).createAccessibilityNodeInfo(id);
                if (node != null && matches.test(node)) {
                    found.set(id);
                }
            }
        });
        assertNotNull(missing, found.get());
        return found.get();
    }

    private int virtualViewAt(float x, float y) {
        AtomicReference<Integer> found = new AtomicReference<>();
        instrumentation.runOnMainSync(() -> found.set(tree.getVirtualViewAt(x, y)));
        return found.get();
    }

    private AccessibilityNodeInfoCompat node(int virtualViewId) {
        AtomicReference<AccessibilityNodeInfoCompat> node = new AtomicReference<>();
        instrumentation.runOnMainSync(() -> node.set(tree.getAccessibilityNodeProvider(view).createAccessibilityNodeInfo(virtualViewId)));
        return node.get();
    }

    // The bounds of a node on the screen, moved back into the view that holds the tree.
    private Rect boundsOf(AccessibilityNodeInfoCompat node) {
        assertNotNull(node);
        Rect bounds = new Rect();
        node.getBoundsInScreen(bounds);
        int[] location = new int[2];
        instrumentation.runOnMainSync(() -> view.getLocationOnScreen(location));
        bounds.offset(-location[0], -location[1]);
        return bounds;
    }
}
