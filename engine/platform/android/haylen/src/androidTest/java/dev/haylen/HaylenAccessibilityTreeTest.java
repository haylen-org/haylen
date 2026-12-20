package dev.haylen;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertFalse;
import static org.junit.Assert.assertNotNull;
import static org.junit.Assert.assertNull;
import static org.junit.Assert.assertTrue;

import android.app.Instrumentation;
import android.graphics.Rect;
import android.view.View;
import androidx.core.view.accessibility.AccessibilityNodeInfoCompat;
import androidx.customview.widget.ExploreByTouchHelper;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.concurrent.atomic.AtomicReference;
import org.junit.After;
import org.junit.Before;
import org.junit.BeforeClass;
import org.junit.Test;
import org.junit.runner.RunWith;

@RunWith(AndroidJUnit4.class)
public class HaylenAccessibilityTreeTest {
    private final Instrumentation instrumentation = InstrumentationRegistry.getInstrumentation();
    private View view;
    private HaylenAccessibilityTree tree;

    // The tree tells the engine library that a service reads it, so the library that holds its natives loads first.
    @BeforeClass
    public static void loadLibrary() {
        System.loadLibrary("haylen-android-tests");
    }

    @Before
    public void attach() {
        instrumentation.runOnMainSync(() -> {
            view = new View(instrumentation.getTargetContext());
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

    private static String button(long id, int order, String label, int top, int states) {
        return String.format("{\"id\": %d, \"parent\": 0, \"order\": %d, \"role\": \"button\", \"label\": \"%s\", \"value\": \"\", \"hint\": \"\", \"bounds\": [0, %d, 200, 40], \"offset\": [0, 0], \"clipsChildren\": false, \"states\": %d, \"actions\": 2}", id, order, label, top, states);
    }

    private static String element(long id, long parent, int order, String role, String label, int x, int y, int width, int height, int offsetY, boolean clipsChildren) {
        int actions = role.equals("button") || role.equals("link") ? 2 : 0;
        return String.format("{\"id\": %d, \"parent\": %d, \"order\": %d, \"role\": \"%s\", \"label\": \"%s\", \"value\": \"\", \"hint\": \"\", \"bounds\": [%d, %d, %d, %d], \"offset\": [0, %d], \"clipsChildren\": %b, \"states\": 0, \"actions\": %d}", id, parent, order, role, label, x, y, width, height, offsetY, clipsChildren, actions);
    }

    // The tree outlives the activity, so every test starts with an update that replaces it.
    private void replace(String... elements) {
        update(true, new long[0], elements);
    }

    private void change(long[] removed, String... elements) {
        update(false, removed, elements);
    }

    private void update(boolean replaces, long[] removed, String... elements) {
        String json = "{\"replaces\": " + replaces + ", \"focused\": 0, \"removed\": " + Arrays.toString(removed) + ", \"elements\": [" + String.join(", ", elements) + "]}";
        HaylenAccessibilityTree.update(json.getBytes(StandardCharsets.UTF_8));
        instrumentation.waitForIdleSync();
    }

    private int virtualViewOf(String label) {
        AtomicReference<Integer> found = new AtomicReference<>();
        instrumentation.runOnMainSync(() -> {
            List<Integer> ids = new ArrayList<>();
            tree.getVisibleVirtualViews(ids);
            for (int id : ids) {
                AccessibilityNodeInfoCompat node = tree.getAccessibilityNodeProvider(view).createAccessibilityNodeInfo(id);
                if (node != null && label.contentEquals(node.getContentDescription())) {
                    found.set(id);
                }
            }
        });
        assertNotNull("No node of the tree reads \"" + label + "\".", found.get());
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
