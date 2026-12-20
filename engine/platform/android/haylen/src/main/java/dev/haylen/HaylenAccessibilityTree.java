package dev.haylen;

import android.graphics.Rect;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.view.View;
import android.view.accessibility.AccessibilityEvent;
import android.view.accessibility.AccessibilityManager;
import androidx.annotation.NonNull;
import androidx.annotation.Nullable;
import androidx.core.view.ViewCompat;
import androidx.core.view.accessibility.AccessibilityEventCompat;
import androidx.core.view.accessibility.AccessibilityNodeInfoCompat;
import androidx.core.view.accessibility.AccessibilityNodeProviderCompat;
import androidx.customview.widget.ExploreByTouchHelper;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

// Serves the elements of the UI of the app to TalkBack and the other accessibility services as virtual views of the surface of the app. The engine hands what each update of its tree changed, and each element keeps its bounds in the content of its parent, so it finds its place on the surface through its parents when a service asks and an element that moves takes its children along without handing them again. The actions that services ask of an element reach the engine, which performs them the way the keyboard and gamepads do. The engine builds the tree while an accessibility service runs or once a service asked for the views. Each element keeps the id of its virtual view while it stays in the tree, the way a view keeps its id, so a node that a service holds, such as the button that a UI test found, describes and acts on that element alone while elements before it come and go, and the node of an element that left the tree is gone, as the node of a removed view is.
final class HaylenAccessibilityTree extends ExploreByTouchHelper implements AccessibilityManager.AccessibilityStateChangeListener {
    // The bits of the states and actions of the engine.
    private static final int DISABLED = 1;
    private static final int CHECKED = 1 << 1;
    private static final int SELECTED = 1 << 2;
    private static final int FOCUSED = 1 << 3;
    private static final int EXPANDED = 1 << 4;
    private static final int ACTION_FOCUS = 1;
    private static final int ACTION_ACTIVATE = 1 << 1;
    private static final int ACTION_INCREMENT = 1 << 2;
    private static final int ACTION_DECREMENT = 1 << 3;
    // The virtual view that says the announcements of the app as a live region, after the elements.
    private static final int ANNOUNCER = Integer.MAX_VALUE;

    private static final Handler main = new Handler(Looper.getMainLooper());
    private static volatile HaylenAccessibilityTree current;
    // The elements that the engine handed, which it hands again only where they change, so they outlive the activity and the surface of an activity that the system creates again serves them at once.
    private static final Elements latest = new Elements();

    // An element as the engine hands it, with its bounds in the content of its parent, its place among its siblings, the place of its children in its content and whether it cuts them to its bounds, in pixels of the surface.
    private record Element(long id, long parent, long order, double x, double y, double width, double height, double offsetX, double offsetY, boolean clipsChildren, String role, String label, String value, String hint, int states, int actions) {
        static Element parse(JSONObject element) throws JSONException {
            JSONArray bounds = element.getJSONArray("bounds");
            JSONArray offset = element.getJSONArray("offset");
            return new Element(element.getLong("id"), element.getLong("parent"), element.getLong("order"), bounds.getDouble(0), bounds.getDouble(1), bounds.getDouble(2), bounds.getDouble(3), offset.getDouble(0), offset.getDouble(1), element.getBoolean("clipsChildren"), element.getString("role"), element.getString("label"), element.getString("value"), element.getString("hint"), element.getInt("states"), element.getInt("actions"));
        }

        boolean placesChildrenLike(Element other) {
            return x == other.x && y == other.y && width == other.width && height == other.height && offsetX == other.offsetX && offsetY == other.offsetY && clipsChildren == other.clipsChildren;
        }

        // A service lists the elements that do something or say something, and a touch finds those that do something or have a label.
        boolean isListed() {
            return actions != 0 || !label.isEmpty() || !value.isEmpty();
        }

        boolean isTouchable() {
            return actions != 0 || !label.isEmpty();
        }
    }

    // What an update of the engine changed: whether it replaces every element, the focus, the elements it removed with their whole branches and the elements that came or changed.
    private record Changes(boolean replaces, long focused, long[] removed, Element[] elements) {
        static Changes parse(byte[] json) {
            try {
                JSONObject changes = new JSONObject(new String(json, StandardCharsets.UTF_8));
                JSONArray removedList = changes.getJSONArray("removed");
                long[] removed = new long[removedList.length()];
                for (int index = 0; index < removed.length; ++index) {
                    removed[index] = removedList.getLong(index);
                }

                JSONArray elementList = changes.getJSONArray("elements");
                Element[] elements = new Element[elementList.length()];
                for (int index = 0; index < elements.length; ++index) {
                    elements[index] = Element.parse(elementList.getJSONObject(index));
                }

                return new Changes(changes.getBoolean("replaces"), changes.getLong("focused"), removed, elements);
            } catch (JSONException error) {
                throw new IllegalStateException("The engine handed changes of the tree of accessible elements that are not valid JSON.", error);
            }
        }
    }

    // A rectangle of the surface by its edges.
    private record Area(double left, double top, double right, double bottom) {
        // The rectangle kept inside this one, which becomes a line without area on the edge of this one once the rectangle lies outside it.
        Area clamp(Area area) {
            return new Area(clamp(area.left, left, right), clamp(area.top, top, bottom), clamp(area.right, left, right), clamp(area.bottom, top, bottom));
        }

        Rect toRect() {
            return new Rect((int) Math.floor(left), (int) Math.floor(top), (int) Math.ceil(right), (int) Math.ceil(bottom));
        }

        private static double clamp(double value, double minimum, double maximum) {
            return Math.max(minimum, Math.min(value, maximum));
        }
    }

    // Where the content of an element starts on the surface and what the element and its ancestors let its children show, which for the elements at the root is the whole surface.
    private record Frame(double contentX, double contentY, @Nullable Area clip) {
        static final Frame ROOT = new Frame(0, 0, null);

        // The part of a child that shows, which a frame that clips cuts down to a line on its edge once the child scrolls out of it.
        Area show(Element child) {
            double left = contentX + child.x;
            double top = contentY + child.y;
            Area placed = new Area(left, top, left + child.width, top + child.height);
            return clip == null ? placed : clip.clamp(placed);
        }

        Frame inner(Element child, Area shown) {
            return new Frame(contentX + child.x - child.offsetX, contentY + child.y - child.offsetY, child.clipsChildren ? shown : clip);
        }
    }

    // What applying an update did: whether elements came, went or moved among their siblings, whether an element that kept its place moved its children on the surface, and the elements that kept their place and changed.
    private record Applied(boolean structureChanged, boolean childrenMoved, List<Long> updated) {}

    // The elements by their ids with the ids of their virtual views, and the children of each element sorted by their order and then their ids, with the elements at the root under 0. Only the main thread reaches them.
    private static final class Elements {
        private final Map<Long, Element> byId = new HashMap<>();
        private final Map<Long, List<Long>> children = new HashMap<>();
        private final Map<Long, Integer> virtualIds = new HashMap<>();
        private final Map<Integer, Long> byVirtualId = new HashMap<>();
        private int nextVirtualId;
        private long focused;

        // The removed branches go before the elements of the update, so an element that an update removes and gives again comes back new with a new virtual view. The elements that came or moved join their parents once every element of the update is in place, so an update may give a parent after its children.
        Applied apply(Changes changes) {
            boolean structureChanged = changes.replaces;
            if (changes.replaces) {
                byId.clear();
                children.clear();
                virtualIds.clear();
                byVirtualId.clear();
            }

            for (long id : changes.removed) {
                structureChanged |= remove(id);
            }

            List<Element> joining = new ArrayList<>();
            List<Long> updated = new ArrayList<>();
            boolean childrenMoved = false;
            for (Element element : changes.elements) {
                Element previous = byId.put(element.id, element);
                if (previous == null) {
                    addVirtualView(element.id);
                    joining.add(element);
                    continue;
                }

                if (previous.parent != element.parent || previous.order != element.order) {
                    detach(previous);
                    joining.add(element);
                    continue;
                }

                if (!previous.equals(element)) {
                    updated.add(element.id);
                    childrenMoved |= !previous.placesChildrenLike(element) && !getChildren(element.id).isEmpty();
                }
            }

            for (Element element : joining) {
                attach(element);
            }

            focused = changes.focused;
            return new Applied(structureChanged || !joining.isEmpty(), childrenMoved, updated);
        }

        @Nullable
        Element find(long id) {
            return byId.get(id);
        }

        @Nullable
        Element findByVirtualId(int virtualViewId) {
            Long id = byVirtualId.get(virtualViewId);
            return id != null ? byId.get(id) : null;
        }

        @Nullable
        Integer getVirtualId(long id) {
            return virtualIds.get(id);
        }

        boolean isEmpty() {
            return byId.isEmpty();
        }

        long getFocused() {
            return focused;
        }

        List<Long> getChildren(long parent) {
            List<Long> list = children.get(parent);
            return list != null ? list : List.of();
        }

        // The part of an element that shows on the surface, which its parents place.
        Area show(Element element) {
            return frameOf(element.parent).show(element);
        }

        private Frame frameOf(long id) {
            if (id == 0) {
                return Frame.ROOT;
            }

            Element element = byId.get(id);
            Frame parent = frameOf(element.parent);
            return parent.inner(element, parent.show(element));
        }

        private boolean remove(long id) {
            Element gone = byId.remove(id);
            if (gone == null) {
                return false;
            }

            detach(gone);
            children.remove(id);
            Integer virtualId = virtualIds.remove(id);
            byVirtualId.remove(virtualId);
            return true;
        }

        private void detach(Element element) {
            List<Long> siblings = children.get(element.parent);
            if (siblings != null) {
                siblings.remove(Long.valueOf(element.id));
            }
        }

        private void attach(Element element) {
            List<Long> siblings = children.computeIfAbsent(element.parent, parent -> new ArrayList<>());
            int found = Collections.binarySearch(siblings, element.id, this::compare);
            siblings.add(found < 0 ? -found - 1 : found, element.id);
        }

        private int compare(long left, long right) {
            int byOrder = Long.compare(byId.get(left).order, byId.get(right).order);
            return byOrder != 0 ? byOrder : Long.compareUnsigned(left, right);
        }

        // The ids go to new elements in turn below the id of the announcer, and start again from zero after the last one, long after any node of the element that held an id was let go.
        private void addVirtualView(long id) {
            int virtualId = nextVirtualId;
            nextVirtualId = virtualId == ANNOUNCER - 1 ? 0 : virtualId + 1;
            virtualIds.put(id, virtualId);
            byVirtualId.put(virtualId, id);
        }
    }

    private final View view;
    private final AccessibilityManager manager;
    private final int[] location = new int[2];
    private NodeProvider provider;
    private long focused;
    private boolean asked;
    private String announcement = "";
    private boolean interrupting;

    private HaylenAccessibilityTree(View view) {
        super(view);
        this.view = view;
        manager = view.getContext().getSystemService(AccessibilityManager.class);
    }

    // Serves the elements on the surface of the activity from now on, until it detaches, starting with the elements that the engine handed. The activity creates its surface before it loads the native library, so it reports whether it wants the tree once the library is loaded.
    static HaylenAccessibilityTree attach(View view) {
        HaylenAccessibilityTree tree = new HaylenAccessibilityTree(view);
        ViewCompat.setAccessibilityDelegate(view, tree);
        tree.manager.addAccessibilityStateChangeListener(tree);
        if (!latest.isEmpty()) {
            tree.invalidateRoot();
        }

        tree.moveFocus(latest.getFocused());
        current = tree;
        return tree;
    }

    void detach() {
        manager.removeAccessibilityStateChangeListener(this);

        if (current == this) {
            current = null;
            nativeWanted(false);
        }
    }

    @Override
    public void onAccessibilityStateChanged(boolean enabled) {
        reportWanted();
    }

    void reportWanted() {
        nativeWanted(asked || manager.isEnabled());
    }

    // Called by the engine on its frame thread with the JSON of what an update of the tree changed.
    static void update(byte[] json) {
        Changes changes = Changes.parse(json);
        main.post(() -> {
            Applied applied = latest.apply(changes);
            HaylenAccessibilityTree tree = current;
            if (tree != null) {
                tree.show(applied, changes.focused);
            }
        });
    }

    // Called by the engine on its frame thread. A screen reader says the text of a live region when it changes, politely after what it says or at once for an assertive region.
    static void announce(byte[] text, boolean interrupt) {
        String said = new String(text, StandardCharsets.UTF_8);
        main.post(() -> {
            HaylenAccessibilityTree tree = current;
            if (tree == null) {
                return;
            }

            boolean joins = tree.announcement.isEmpty();
            tree.announcement = said;
            tree.interrupting = interrupt;
            if (joins) {
                tree.invalidateRoot();
            }

            tree.invalidateVirtualView(ANNOUNCER, AccessibilityEventCompat.CONTENT_CHANGE_TYPE_TEXT);
        });
    }

    // Elements that come, go or move among their siblings, or an element that moves its children on the surface, change the views below the surface, and otherwise only the elements that changed tell the services so.
    private void show(Applied applied, long focusedId) {
        if (applied.structureChanged || applied.childrenMoved) {
            invalidateRoot();
        } else {
            for (long id : applied.updated) {
                invalidateVirtualView(latest.getVirtualId(id));
            }
        }

        moveFocus(focusedId);
    }

    // A focus that moved in the UI moves the accessibility focus of a running screen reader along.
    private void moveFocus(long focusedId) {
        if (focusedId == focused) {
            return;
        }

        focused = focusedId;
        Integer virtualId = latest.getVirtualId(focusedId);
        if (virtualId != null && manager.isTouchExplorationEnabled()) {
            getAccessibilityNodeProvider(view).performAction(virtualId, AccessibilityNodeInfoCompat.ACTION_ACCESSIBILITY_FOCUS, null);
        }
    }

    private boolean isShown(int virtualViewId) {
        if (virtualViewId == HOST_ID) {
            return true;
        }

        if (virtualViewId == ANNOUNCER) {
            return !announcement.isEmpty();
        }

        return latest.findByVirtualId(virtualViewId) != null;
    }

    @NonNull
    @Override
    public AccessibilityNodeProviderCompat getAccessibilityNodeProvider(@NonNull View host) {
        if (provider == null) {
            provider = new NodeProvider(super.getAccessibilityNodeProvider(host));
        }

        return provider;
    }

    // The provider of the helper, which answers no node for a virtual view that the tree no longer holds, so a service that asks for a node it kept learns that its element is gone.
    private final class NodeProvider extends AccessibilityNodeProviderCompat {
        private final AccessibilityNodeProviderCompat helper;

        NodeProvider(AccessibilityNodeProviderCompat helper) {
            this.helper = helper;
        }

        @Nullable
        @Override
        public AccessibilityNodeInfoCompat createAccessibilityNodeInfo(int virtualViewId) {
            if (!isShown(virtualViewId)) {
                return null;
            }

            return helper.createAccessibilityNodeInfo(virtualViewId);
        }

        @Override
        public boolean performAction(int virtualViewId, int action, @Nullable Bundle arguments) {
            return helper.performAction(virtualViewId, action, arguments);
        }

        @Nullable
        @Override
        public AccessibilityNodeInfoCompat findFocus(int focus) {
            return helper.findFocus(focus);
        }
    }

    private void markAsked() {
        if (!asked) {
            asked = true;
            reportWanted();
        }
    }

    // The innermost element under the point that does something or has a label, which the later elements in the order of a reader are.
    @Override
    protected int getVirtualViewAt(float x, float y) {
        markAsked();

        long found = findAt(0, Frame.ROOT, (int) x, (int) y);
        Integer virtualId = latest.getVirtualId(found);
        return virtualId != null ? virtualId : INVALID_ID;
    }

    // The later children and their branches come before the earlier ones, and the branch of an element before the element. An element that cuts its children to its bounds holds none of them at a point outside its bounds.
    private long findAt(long parent, Frame frame, int x, int y) {
        List<Long> children = latest.getChildren(parent);
        for (int index = children.size() - 1; index >= 0; --index) {
            Element element = latest.find(children.get(index));
            Area shown = frame.show(element);
            boolean holds = shown.toRect().contains(x, y);
            if (holds || !element.clipsChildren) {
                long inner = findAt(element.id, frame.inner(element, shown), x, y);
                if (inner != 0) {
                    return inner;
                }
            }

            if (holds && element.isTouchable()) {
                return element.id;
            }
        }

        return 0;
    }

    @Override
    protected void getVisibleVirtualViews(List<Integer> virtualViewIds) {
        markAsked();

        listVirtualViews(0, virtualViewIds);
        if (!announcement.isEmpty()) {
            virtualViewIds.add(ANNOUNCER);
        }
    }

    // The elements in the order of a reader, each before its children.
    private void listVirtualViews(long parent, List<Integer> virtualViewIds) {
        for (long id : latest.getChildren(parent)) {
            if (latest.find(id).isListed()) {
                virtualViewIds.add(latest.getVirtualId(id));
            }

            listVirtualViews(id, virtualViewIds);
        }
    }

    // The classes of Android widgets tell services how to describe each role. A menu is the list that the popup menus of Android show, and a link, which no class of Android describes, is a text that activates.
    @Override
    protected void onPopulateNodeForVirtualView(int virtualViewId, @NonNull AccessibilityNodeInfoCompat node) {
        markAsked();

        if (virtualViewId == ANNOUNCER) {
            node.setClassName("android.widget.TextView");
            setBounds(node, new Rect(0, 0, view.getWidth(), view.getHeight()));
            node.setText(announcement);
            node.setLiveRegion(interrupting ? ViewCompat.ACCESSIBILITY_LIVE_REGION_ASSERTIVE : ViewCompat.ACCESSIBILITY_LIVE_REGION_POLITE);
            return;
        }

        // The helper still describes a virtual view that left the tree when it tells services that the view lost the accessibility focus.
        Element element = latest.findByVirtualId(virtualViewId);
        if (element == null) {
            setBounds(node, new Rect());
            node.setContentDescription("");
            return;
        }

        node.setClassName(classOf(element.role));
        setBounds(node, latest.show(element).toRect());
        if (element.role.equals("textField")) {
            node.setText(element.value);
            node.setHintText(element.label);
        } else {
            node.setContentDescription(element.label);
            if (!element.value.isEmpty()) {
                node.setStateDescription(element.value);
            }
        }

        if (!element.hint.isEmpty()) {
            node.setTooltipText(element.hint);
        }

        node.setHeading(element.role.equals("heading"));
        boolean checkable = element.role.equals("checkBox") || element.role.equals("switch") || element.role.equals("radioButton");
        node.setCheckable(checkable);
        node.setChecked((element.states & CHECKED) != 0 ? AccessibilityNodeInfoCompat.CHECKED_STATE_TRUE : AccessibilityNodeInfoCompat.CHECKED_STATE_FALSE);
        node.setSelected((element.states & SELECTED) != 0);
        node.setEnabled((element.states & DISABLED) == 0);
        if ((element.states & EXPANDED) != 0) {
            node.setExpandedState(AccessibilityNodeInfoCompat.EXPANDED_STATE_FULL);
        }

        node.setFocusable((element.actions & ACTION_FOCUS) != 0);
        node.setFocused((element.states & FOCUSED) != 0);
        if ((element.actions & ACTION_ACTIVATE) != 0) {
            node.setClickable(true);
            node.addAction(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_CLICK);
        }

        if ((element.actions & ACTION_INCREMENT) != 0) {
            node.addAction(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_SCROLL_FORWARD);
        }

        if ((element.actions & ACTION_DECREMENT) != 0) {
            node.addAction(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_SCROLL_BACKWARD);
        }
    }

    @Override
    protected boolean onPerformActionForVirtualView(int virtualViewId, int action, @Nullable Bundle arguments) {
        Element element = latest.findByVirtualId(virtualViewId);
        if (element == null) {
            return false;
        }

        int engineAction = switch (action) {
            case AccessibilityNodeInfoCompat.ACTION_CLICK -> ACTION_ACTIVATE;
            case AccessibilityNodeInfoCompat.ACTION_SCROLL_FORWARD -> ACTION_INCREMENT;
            case AccessibilityNodeInfoCompat.ACTION_SCROLL_BACKWARD -> ACTION_DECREMENT;
            default -> 0;
        };
        if ((element.actions & engineAction) == 0) {
            return false;
        }

        nativePerform(element.id, engineAction);
        return true;
    }

    // A service that moves its accessibility focus to an element moves the focus of the UI there.
    @Override
    protected void onPopulateEventForVirtualView(int virtualViewId, @NonNull AccessibilityEvent event) {
        Element element = latest.findByVirtualId(virtualViewId);
        if (element == null) {
            return;
        }

        event.setContentDescription(element.label);
        if (event.getEventType() == AccessibilityEvent.TYPE_VIEW_ACCESSIBILITY_FOCUSED && (element.actions & ACTION_FOCUS) != 0 && element.id != focused) {
            nativePerform(element.id, ACTION_FOCUS);
        }
    }

    // Services read the bounds of a node on the screen, so the bounds in the view move by where the view lies on the screen, as the helper moves bounds in the parent.
    private void setBounds(AccessibilityNodeInfoCompat node, Rect bounds) {
        view.getLocationOnScreen(location);
        bounds.offset(location[0] - view.getScrollX(), location[1] - view.getScrollY());
        node.setBoundsInScreen(bounds);
    }

    private static String classOf(String role) {
        return switch (role) {
            case "button", "tab", "menuItem" -> "android.widget.Button";
            case "checkBox" -> "android.widget.CheckBox";
            case "switch" -> "android.widget.Switch";
            case "radioButton" -> "android.widget.RadioButton";
            case "radioGroup" -> "android.widget.RadioGroup";
            case "slider" -> "android.widget.SeekBar";
            case "textField" -> "android.widget.EditText";
            case "comboBox" -> "android.widget.Spinner";
            case "progressBar" -> "android.widget.ProgressBar";
            case "image" -> "android.widget.ImageView";
            case "list", "menu" -> "android.widget.ListView";
            case "scrollArea" -> "android.widget.ScrollView";
            case "tabList" -> "android.widget.TabWidget";
            case "text", "heading", "alert", "link" -> "android.widget.TextView";
            default -> "android.view.ViewGroup";
        };
    }

    private static native void nativeWanted(boolean wanted);

    private static native void nativePerform(long element, int action);
}
