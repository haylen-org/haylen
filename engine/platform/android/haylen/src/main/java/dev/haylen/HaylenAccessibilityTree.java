package dev.haylen;

import android.graphics.Rect;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.SparseArray;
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
import java.nio.BufferUnderflowException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

// Serves the elements of the UI of the app to TalkBack and the other accessibility services as virtual views of the surface of the app. The engine hands what each update of its tree changed, and each element keeps its bounds in the content of its parent, so it finds its place on the surface through its parents when a service asks and an element that moves takes its children along without handing them again. The actions that services ask of an element reach the engine, which performs them the way the keyboard and gamepads do. The engine builds the tree while an accessibility service runs or once a service asked for the views. The surface of the presentation of each output on another display serves the elements of the GUIs on the output the same way, with a tree of its own. Each element keeps the id of its virtual view while it stays in the tree, the way a view keeps its id, so a node that a service holds, such as the button that a UI test found, describes and acts on that element alone while elements before it come and go, and the node of an element that left the tree is gone, as the node of a removed view is.
final class HaylenAccessibilityTree extends ExploreByTouchHelper implements AccessibilityManager.AccessibilityStateChangeListener {
    // The bits of the states and actions of the engine.
    private static final int DISABLED = 1;
    private static final int CHECKED = 1 << 1;
    private static final int SELECTED = 1 << 2;
    private static final int EXPANDED = 1 << 4;
    private static final int SIDEWAYS = 1 << 8;
    private static final int ACTION_FOCUS = 1;
    private static final int ACTION_ACTIVATE = 1 << 1;
    private static final int ACTION_INCREMENT = 1 << 2;
    private static final int ACTION_DECREMENT = 1 << 3;
    private static final int ACTION_SET_SELECTION = 1 << 4;
    private static final int ACTION_REPLACE_TEXT = 1 << 5;
    private static final int ACTION_LONG_PRESS = 1 << 6;
    private static final int ACTION_SCROLL_INTO_VIEW = 1 << 7;
    private static final int ACTION_SCROLL_FORWARD = 1 << 8;
    private static final int ACTION_SCROLL_BACKWARD = 1 << 9;
    private static final int PAGES = ACTION_SCROLL_FORWARD | ACTION_SCROLL_BACKWARD;
    private static final int LIVE_POLITE = 1;
    private static final int LIVE_ASSERTIVE = 2;
    // The roles of the engine by their place in its list of roles.
    private static final String[] ROLES = {"group", "text", "heading", "image", "button", "checkBox", "switch", "radioGroup", "radioButton", "tabList", "tab", "slider", "textField", "comboBox", "progressBar", "list", "menu", "menuItem", "scrollArea", "link", "dialog", "alert", "playArea"};
    private static final int GRANULARITIES = AccessibilityNodeInfoCompat.MOVEMENT_GRANULARITY_CHARACTER | AccessibilityNodeInfoCompat.MOVEMENT_GRANULARITY_WORD | AccessibilityNodeInfoCompat.MOVEMENT_GRANULARITY_LINE;
    // The virtual view that says the announcements of the app as a live region, after the elements.
    private static final int ANNOUNCER = Integer.MAX_VALUE;

    private static final Handler main = new Handler(Looper.getMainLooper());

    // The tree of the process, which `HaylenProcess` keeps: the tree of the surface that serves the elements, and the elements that the engine handed, which it hands again only where they change, so they outlive the activity and the surface of an activity that the system creates again serves them at once. The trees of the outputs live with their presentations, on the main thread.
    static final class State {
        private volatile HaylenAccessibilityTree current;
        private final Elements latest = new Elements();
        private final SparseArray<HaylenAccessibilityTree> outputs = new SparseArray<>();
    }

    // An element as the engine hands it, with its bounds in the content of its parent, its place among its siblings, the place of its children in its content and whether it cuts them to its bounds, in pixels of the surface. An element whose value a reader moves through by character has the start of each character in UTF-16 units of its value, the characters where its words and lines start and its selection, by their places among its characters.
    private record Element(long id, long parent, long order, float x, float y, float width, float height, float offsetX, float offsetY, boolean clipsChildren, long nativeView, String role, String roleDescription, String label, String value, String hint, int states, int actions, int live, int[] characterStarts, int[] wordStarts, int[] lineStarts, int selectionStart, int selectionEnd, int itemCount, int itemPlace) {
        static Element read(ByteBuffer records) {
            long id = records.getLong();
            long parent = records.getLong();
            long order = Integer.toUnsignedLong(records.getInt());
            float x = records.getFloat();
            float y = records.getFloat();
            float width = records.getFloat();
            float height = records.getFloat();
            float offsetX = records.getFloat();
            float offsetY = records.getFloat();
            String role = ROLES[records.get()];
            int live = records.get();
            boolean clipsChildren = records.get() != 0;
            int states = Short.toUnsignedInt(records.getShort());
            int actions = Short.toUnsignedInt(records.getShort());
            long nativeView = records.getLong();
            String roleDescription = readText(records);
            String label = readText(records);
            String value = readText(records);
            String hint = readText(records);
            int[] characterStarts = readPlaces(records);
            int[] wordStarts = readPlaces(records);
            int[] lineStarts = readPlaces(records);
            int selectionStart = records.getInt();
            int selectionEnd = records.getInt();
            int itemCount = records.getInt();
            int itemPlace = records.getInt();
            return new Element(id, parent, order, x, y, width, height, offsetX, offsetY, clipsChildren, nativeView, role, roleDescription, label, value, hint, states, actions, live, characterStarts, wordStarts, lineStarts, selectionStart, selectionEnd, itemCount, itemPlace);
        }

        private static String readText(ByteBuffer records) {
            byte[] bytes = new byte[records.getInt()];
            records.get(bytes);
            return new String(bytes, StandardCharsets.UTF_8);
        }

        private static int[] readPlaces(ByteBuffer records) {
            int[] places = new int[records.getInt()];
            for (int index = 0; index < places.length; ++index) {
                places[index] = records.getInt();
            }

            return places;
        }

        boolean sameAs(Element other) {
            boolean place = placesChildrenLike(other) && parent == other.parent && order == other.order;
            boolean content = role.equals(other.role) && roleDescription.equals(other.roleDescription) && label.equals(other.label) && value.equals(other.value) && hint.equals(other.hint) && states == other.states && actions == other.actions && live == other.live;
            boolean text = Arrays.equals(characterStarts, other.characterStarts) && Arrays.equals(wordStarts, other.wordStarts) && Arrays.equals(lineStarts, other.lineStarts) && selectionStart == other.selectionStart && selectionEnd == other.selectionEnd;
            return place && content && text && itemCount == other.itemCount && itemPlace == other.itemPlace;
        }

        boolean placesChildrenLike(Element other) {
            return x == other.x && y == other.y && width == other.width && height == other.height && offsetX == other.offsetX && offsetY == other.offsetY && clipsChildren == other.clipsChildren;
        }

        // A live element tells a label or a value that came or changed.
        boolean tells(@Nullable Element previous) {
            return live != 0 && (previous == null || !label.equals(previous.label) || !value.equals(previous.value));
        }

        boolean isScrolledLike(Element other) {
            return offsetX == other.offsetX && offsetY == other.offsetY;
        }

        boolean canPage() {
            return (actions & PAGES) != 0;
        }

        // A service lists the elements that do something or say something, the lists and the areas that scroll, which it finds around their rows, the rows themselves, and those whose node shows a native view, which it reads as their child, and a touch finds those that a person presses or that have a label.
        boolean isListed() {
            return (actions & ~ACTION_SCROLL_INTO_VIEW) != 0 || !label.isEmpty() || !value.isEmpty() || nativeView != 0 || itemCount != 0 || itemPlace != 0;
        }

        boolean isTouchable() {
            return (actions & ~(ACTION_SCROLL_INTO_VIEW | PAGES)) != 0 || !label.isEmpty();
        }

        boolean hasCharacters() {
            return characterStarts.length > 0;
        }

        int characterCount() {
            return characterStarts.length;
        }

        // The place in UTF-16 units of the value where a character starts, where the count of the characters is the end of the value.
        int toUnits(int character) {
            return character < characterStarts.length ? characterStarts[character] : value.length();
        }

        // The character that holds a place in UTF-16 units of the value, where a place at or past the end is the count of the characters.
        int toCharacter(int units) {
            if (units >= value.length()) {
                return characterStarts.length;
            }

            int found = Arrays.binarySearch(characterStarts, Math.max(units, 0));
            return found >= 0 ? found : -found - 2;
        }

        boolean isBlank(int character) {
            return Character.isWhitespace(value.codePointAt(toUnits(character)));
        }
    }

    // What an update of the engine changed: whether it replaces every element, the focus, the elements it removed with their whole branches and the elements that came or changed, as the records of the engine give them in little-endian order.
    private record Changes(boolean replaces, long focused, long[] removed, Element[] elements) {
        static Changes read(byte[] bytes) {
            try {
                ByteBuffer records = ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN);
                boolean replaces = records.get() != 0;
                long focused = records.getLong();
                long[] removed = new long[records.getInt()];
                for (int index = 0; index < removed.length; ++index) {
                    removed[index] = records.getLong();
                }

                Element[] elements = new Element[records.getInt()];
                for (int index = 0; index < elements.length; ++index) {
                    elements[index] = Element.read(records);
                }

                return new Changes(replaces, focused, removed, elements);
            } catch (BufferUnderflowException | ArrayIndexOutOfBoundsException error) {
                throw new IllegalStateException("The engine handed changes of the tree of accessible elements that end before their last element.", error);
            }
        }
    }

    // A move through the text of an element that the services hear as the part of its value that the move passed, in UTF-16 units of the value.
    private record Traversal(int virtualViewId, int action, int granularity, int from, int to) {}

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

    // What applying an update did: whether elements came, went or moved among their siblings, whether an element that kept its place moved its children on the surface, the elements that kept their place and changed, the live elements that tell what they say, and the areas whose content scrolled.
    private record Applied(boolean structureChanged, boolean childrenMoved, List<Long> updated, List<Long> told, List<Long> scrolled) {}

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
            List<Long> told = new ArrayList<>();
            List<Long> scrolled = new ArrayList<>();
            boolean childrenMoved = false;
            for (Element element : changes.elements) {
                Element previous = byId.put(element.id, element);
                if (element.tells(previous)) {
                    told.add(element.id);
                }

                if (previous != null && !previous.isScrolledLike(element)) {
                    scrolled.add(element.id);
                }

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

                if (!previous.sameAs(element)) {
                    updated.add(element.id);
                    childrenMoved |= !previous.placesChildrenLike(element) && !getChildren(element.id).isEmpty();
                }
            }

            for (Element element : joining) {
                attach(element);
            }

            focused = changes.focused;
            return new Applied(structureChanged || !joining.isEmpty(), childrenMoved, updated, told, scrolled);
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

        @Nullable
        Integer getVirtualIdOfView(long view) {
            for (Element element : byId.values()) {
                if (element.nativeView == view) {
                    return virtualIds.get(element.id);
                }
            }

            return null;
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

        // The nearest element around this one that a service lists, or 0 for the surface.
        long getListedParent(Element element) {
            long parent = element.parent;
            while (parent != 0 && !byId.get(parent).isListed()) {
                parent = byId.get(parent).parent;
            }

            return parent;
        }

        // The nearest elements inside this one that a service lists, in the order of a reader.
        void listChildren(long parent, List<Integer> virtualViewIds) {
            for (long id : getChildren(parent)) {
                if (byId.get(id).isListed()) {
                    virtualViewIds.add(virtualIds.get(id));
                } else {
                    listChildren(id, virtualViewIds);
                }
            }
        }

        // The nearest list around an element, or nothing for an element outside every list.
        @Nullable
        Element findList(Element element) {
            Element around = byId.get(element.parent);
            while (around != null && around.itemCount == 0) {
                around = byId.get(around.parent);
            }

            return around;
        }

        // The places of the first and the last item of a list that show, or nothing while none does.
        @Nullable
        int[] findShownItems(Element list) {
            int first = Integer.MAX_VALUE;
            int last = 0;
            for (long id : getChildren(list.id)) {
                Element item = byId.get(id);
                if (item.itemPlace != 0 && !show(item).toRect().isEmpty()) {
                    first = Math.min(first, item.itemPlace);
                    last = Math.max(last, item.itemPlace);
                }
            }

            return last != 0 ? new int[] {first, last} : null;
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
    // The elements that the surface serves: those of the process on the surface of the activity, which every such surface serves, or those of an output on the surface of its presentation.
    private final Elements latest;
    // The output whose presentation shows the surface, or 0 for the surface of the activity.
    private final int output;
    private final int[] location = new int[2];
    private NodeProvider provider;
    private long focused;
    // The elements that a service moved its focus to and whose focus the engine was asked for, the oldest first, until the engine answers.
    private final ArrayDeque<Long> followed = new ArrayDeque<>();
    private boolean asked;
    private String announcement = "";
    private boolean interrupting;
    // Where a reader stands in the text of each element without a selection, by the place among its characters, which a move through the text starts from.
    private final Map<Long, Integer> readingPlaces = new HashMap<>();
    @Nullable private Traversal traversal;

    private HaylenAccessibilityTree(View view, Elements elements, int number) {
        super(view);
        this.view = view;
        latest = elements;
        output = number;
        manager = view.getContext().getSystemService(AccessibilityManager.class);

        // The focus of the UI often moves while a native view or a text field still holds the input focus, so the virtual views follow it once the surface has the input focus back.
        view.setOnFocusChangeListener((focusedView, gained) -> {
            if (gained) {
                followInputFocus(latest.getVirtualId(focused));
            }
        });
    }

    private static State state() {
        return HaylenProcess.get().accessibilityTree();
    }

    // Serves the elements on the surface of the activity from now on, until it detaches, starting with the elements that the engine handed. The activity creates its surface before it loads the native library, so it reports whether it wants the tree once the library is loaded.
    static HaylenAccessibilityTree attach(View view) {
        HaylenAccessibilityTree tree = new HaylenAccessibilityTree(view, state().latest, 0);
        ViewCompat.setAccessibilityDelegate(view, tree);
        tree.manager.addAccessibilityStateChangeListener(tree);
        if (!tree.latest.isEmpty()) {
            tree.invalidateRoot();
        }

        tree.moveFocus(tree.latest.getFocused());
        state().current = tree;
        return tree;
    }

    // The virtual view of the element whose node shows the native view, which screen readers read as the parent of the view.
    @Nullable
    Integer findVirtualIdOfView(long nativeView) {
        return latest.getVirtualIdOfView(nativeView);
    }

    // Tells the services that the element whose node shows the native view gained or lost it, since they keep the node that they read before.
    void updateView(long nativeView) {
        Integer virtualId = latest.getVirtualIdOfView(nativeView);
        if (virtualId != null) {
            invalidateVirtualView(virtualId);
        }
    }

    // Serves the elements of the GUIs on an output on the surface of its presentation, which takes the hover of a finger that explores it, until the presentation goes. The engine hands the elements of an output once its surface came, so the tree is there before them.
    static HaylenAccessibilityTree attachOutput(int number, View view) {
        HaylenAccessibilityTree tree = new HaylenAccessibilityTree(view, new Elements(), number);
        ViewCompat.setAccessibilityDelegate(view, tree);
        view.setOnHoverListener((hovered, event) -> tree.dispatchHoverEvent(event));
        tree.manager.addAccessibilityStateChangeListener(tree);
        state().outputs.put(number, tree);
        tree.reportWanted();
        return tree;
    }

    void detach() {
        manager.removeAccessibilityStateChangeListener(this);

        State state = state();
        if (output != 0) {
            state.outputs.remove(output);
            reportOutputsWanted();
            return;
        }

        if (state.current == this) {
            state.current = null;
            nativeWanted(false);
        }
    }

    @Override
    public void onAccessibilityStateChanged(boolean enabled) {
        reportWanted();
    }

    void reportWanted() {
        if (output != 0) {
            reportOutputsWanted();
            return;
        }

        nativeWanted(asked || manager.isEnabled());
    }

    // The engine builds the trees of the outputs while a service runs or once a service asked one of their surfaces for its views.
    private static void reportOutputsWanted() {
        SparseArray<HaylenAccessibilityTree> outputs = state().outputs;
        boolean wanted = false;
        for (int index = 0; index < outputs.size(); ++index) {
            HaylenAccessibilityTree tree = outputs.valueAt(index);
            wanted |= tree.asked || tree.manager.isEnabled();
        }

        nativeOutputsWanted(wanted);
    }

    // Called by the engine on its frame thread with the records of what an update of the tree changed.
    static void update(byte[] records) {
        Changes changes = Changes.read(records);
        main.post(() -> {
            State state = state();
            Applied applied = state.latest.apply(changes);
            HaylenAccessibilityTree tree = state.current;
            if (tree != null) {
                tree.show(applied, changes.focused);
            }
        });
    }

    // Called by the engine on its frame thread with the records of what an update of the tree of an output changed, which reach the tree of its presentation while it shows.
    static void updateOutput(int number, byte[] records) {
        Changes changes = Changes.read(records);
        main.post(() -> {
            HaylenAccessibilityTree tree = state().outputs.get(number);
            if (tree != null) {
                tree.show(tree.latest.apply(changes), changes.focused);
            }
        });
    }

    // Called by the engine on its frame thread. A screen reader says the text of a live region when it changes, politely after what it says or at once for an assertive region.
    static void announce(byte[] text, boolean interrupt) {
        String said = new String(text, StandardCharsets.UTF_8);
        main.post(() -> {
            HaylenAccessibilityTree tree = state().current;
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

    // Elements that come, go or move among their siblings, or an element that moves its children on the surface, change the views below the surface, and otherwise only the elements that changed tell the services so. A live element that tells what it says changes its text, which the services say as the change of a live region, and an area that scrolled tells so, which a service that asked for a page waits for before it moves to the next row.
    private void show(Applied applied, long focusedId) {
        if (applied.structureChanged || applied.childrenMoved) {
            invalidateRoot();
        } else {
            for (long id : applied.updated) {
                invalidateVirtualView(latest.getVirtualId(id));
            }
        }

        if (applied.structureChanged) {
            readingPlaces.keySet().removeIf(id -> latest.find(id) == null);
        }

        for (long id : applied.told) {
            invalidateVirtualView(latest.getVirtualId(id), AccessibilityEventCompat.CONTENT_CHANGE_TYPE_TEXT);
        }

        for (long id : applied.scrolled) {
            sendEventForVirtualView(latest.getVirtualId(id), AccessibilityEvent.TYPE_VIEW_SCROLLED);
        }

        moveFocus(focusedId);
    }

    // A focus that moved in the UI moves the input focus of the virtual views and the accessibility focus of a running screen reader along. The focus is known before both move, since they report it back, and a focus that the engine gave never asks the engine for it again. The answer to an element that the reader left since moves neither, so a reader that goes on fast never comes back.
    private void moveFocus(long focusedId) {
        Integer virtualId = latest.getVirtualId(focusedId);
        boolean moved = focusedId != focused;
        focused = focusedId;
        if (moved && isLateAnswer(focusedId)) {
            return;
        }

        followInputFocus(virtualId);

        if (moved && virtualId != null && manager.isTouchExplorationEnabled()) {
            getAccessibilityNodeProvider(view).performAction(virtualId, AccessibilityNodeInfoCompat.ACTION_ACCESSIBILITY_FOCUS, null);
        }
    }

    // Moves the focus of the UI to an element that a service moved its own focus to, unless it is there or on its way there.
    private void askForFocus(Element element) {
        long expected = followed.isEmpty() ? focused : followed.getLast();
        if ((element.actions & ACTION_FOCUS) == 0 || element.id == expected) {
            return;
        }

        followed.addLast(element.id);
        nativePerform(element.id, ACTION_FOCUS, 0, 0, null);
    }

    // The engine answers in the order it was asked and may leave out an element that takes no focus, so an answer ends the ones before it too, and a focus that no reader asked for ends them all.
    private boolean isLateAnswer(long focusedId) {
        if (!followed.contains(focusedId)) {
            followed.clear();
            return false;
        }

        long answered = followed.removeFirst();
        while (answered != focusedId) {
            answered = followed.removeFirst();
        }

        return !followed.isEmpty();
    }

    // The node of the control that holds the focus of the UI reads as focused, as the node of a native control that holds the input focus does, so services and UI tests see where the focus is. Each update of the elements moves it, and so does the input focus that comes back to the surface, since the virtual views take it only while the surface holds the focus of its window and not while a native view or a field that edits holds it.
    private void followInputFocus(@Nullable Integer virtualId) {
        if (!view.isFocused()) {
            return;
        }

        if (virtualId == null) {
            if (getKeyboardFocusedVirtualViewId() != INVALID_ID) {
                clearKeyboardFocusForVirtualView(getKeyboardFocusedVirtualViewId());
            }
            return;
        }

        requestKeyboardFocusForVirtualView(virtualId);
    }

    // A service that moves the input focus to a node, such as the focus action of switch access, moves the focus of the UI there.
    @Override
    protected void onVirtualViewKeyboardFocusChanged(int virtualViewId, boolean hasFocus) {
        Element element = hasFocus ? latest.findByVirtualId(virtualViewId) : null;
        if (element != null) {
            askForFocus(element);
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

    // The provider of the helper, which answers no node for a virtual view that the tree no longer holds, so a service that asks for a node it kept learns that its element is gone. The helper gives every virtual view to the surface, while a view belongs to the one around it, so a service that looks for what scrolls a row finds its list.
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

            AccessibilityNodeInfoCompat node = helper.createAccessibilityNodeInfo(virtualViewId);
            if (virtualViewId == HOST_ID && node != null) {
                keepOwnChildren(node);
            }

            return node;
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

    private void keepOwnChildren(AccessibilityNodeInfoCompat surface) {
        List<Integer> listed = new ArrayList<>();
        listVirtualViews(0, listed);
        for (int virtualViewId : listed) {
            if (latest.getListedParent(latest.findByVirtualId(virtualViewId)) != 0) {
                surface.removeChild(view, virtualViewId);
            }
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

    // The surface takes the input focus for the keys of the app, but it is no control of its own, and a screen reader reads the texts inside a node that takes the focus as part of that node instead of stopping at each of them.
    @Override
    protected void onPopulateNodeForHost(@NonNull AccessibilityNodeInfoCompat node) {
        node.setFocusable(false);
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

        long parent = latest.getListedParent(element);
        if (parent != 0) {
            node.setParent(view, latest.getVirtualId(parent));
        }

        List<Integer> children = new ArrayList<>();
        latest.listChildren(element.id, children);
        for (int child : children) {
            node.addChild(view, child);
        }

        node.setClassName(classOf(element));
        node.setRoleDescription(element.roleDescription.isEmpty() ? null : element.roleDescription);
        setBounds(node, latest.show(element).toRect());
        if (element.role.equals("textField") || element.hasCharacters()) {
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
        describeItems(element, node);
        HaylenNativeViewHost host = element.nativeView != 0 ? HaylenNativeViews.findHost(element.nativeView) : null;
        if (host != null && host.isGrafted()) {
            node.addChild(host);
        }
        if ((element.actions & ACTION_ACTIVATE) != 0) {
            node.setClickable(true);
            node.addAction(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_CLICK);
        }

        if ((element.actions & ACTION_LONG_PRESS) != 0) {
            node.setLongClickable(true);
            node.addAction(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_LONG_CLICK);
        }

        node.setScrollable(element.canPage());
        if ((element.actions & ACTION_SCROLL_INTO_VIEW) != 0) {
            node.addAction(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_SHOW_ON_SCREEN);
        }

        if ((element.actions & (ACTION_INCREMENT | ACTION_SCROLL_FORWARD)) != 0) {
            node.addAction(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_SCROLL_FORWARD);
        }

        if ((element.actions & (ACTION_DECREMENT | ACTION_SCROLL_BACKWARD)) != 0) {
            node.addAction(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_SCROLL_BACKWARD);
        }

        if (element.live == LIVE_POLITE || element.live == LIVE_ASSERTIVE) {
            node.setLiveRegion(element.live == LIVE_ASSERTIVE ? ViewCompat.ACCESSIBILITY_LIVE_REGION_ASSERTIVE : ViewCompat.ACCESSIBILITY_LIVE_REGION_POLITE);
        }

        if (element.hasCharacters()) {
            describeText(virtualViewId, element, node);
        }
    }

    // A list tells its items as the lists of Android do, in one column, or in one row for a list that scrolls from side to side, so TalkBack says how many it has as it enters and where each one stands.
    private void describeItems(Element element, AccessibilityNodeInfoCompat node) {
        if (element.itemCount != 0) {
            boolean sideways = (element.states & SIDEWAYS) != 0;
            node.setCollectionInfo(AccessibilityNodeInfoCompat.CollectionInfoCompat.obtain(sideways ? 1 : element.itemCount, sideways ? element.itemCount : 1, false));
        }

        Element list = element.itemPlace != 0 ? latest.findList(element) : null;
        if (list != null) {
            boolean sideways = (list.states & SIDEWAYS) != 0;
            int place = element.itemPlace - 1;
            node.setCollectionItemInfo(AccessibilityNodeInfoCompat.CollectionItemInfoCompat.obtain(sideways ? 0 : place, 1, sideways ? place : 0, 1, element.role.equals("heading"), (element.states & SELECTED) != 0));
        }
    }

    // The services move through the characters, words and lines of the value, select a part of it where the element takes a selection and set the whole text where it takes a new one.
    private void describeText(int virtualViewId, Element element, AccessibilityNodeInfoCompat node) {
        node.setMovementGranularities(GRANULARITIES);
        node.addAction(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_NEXT_AT_MOVEMENT_GRANULARITY);
        node.addAction(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_PREVIOUS_AT_MOVEMENT_GRANULARITY);
        if ((element.actions & ACTION_SET_SELECTION) != 0) {
            // From Android 17 on, a selection keeps the source that the node has at this moment and counts only for a node with the same one, which the helper sets after this description.
            node.setSource(view, virtualViewId);
            node.setTextSelection(element.toUnits(element.selectionStart), element.toUnits(element.selectionEnd));
            node.addAction(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_SET_SELECTION);
        }

        if ((element.actions & ACTION_REPLACE_TEXT) != 0) {
            node.setEditable(true);
            node.addAction(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_SET_TEXT);
        }
    }

    @Override
    protected boolean onPerformActionForVirtualView(int virtualViewId, int action, @Nullable Bundle arguments) {
        Element element = latest.findByVirtualId(virtualViewId);
        if (element == null) {
            return false;
        }

        if (element.hasCharacters()) {
            switch (action) {
                case AccessibilityNodeInfoCompat.ACTION_NEXT_AT_MOVEMENT_GRANULARITY, AccessibilityNodeInfoCompat.ACTION_PREVIOUS_AT_MOVEMENT_GRANULARITY -> {
                    return traverse(virtualViewId, element, action, arguments);
                }
                case AccessibilityNodeInfoCompat.ACTION_SET_SELECTION -> {
                    return select(element, arguments);
                }
                case AccessibilityNodeInfoCompat.ACTION_SET_TEXT -> {
                    return replaceText(element, arguments);
                }
                default -> {}
            }
        }

        int engineAction = switch (action) {
            case AccessibilityNodeInfoCompat.ACTION_CLICK -> ACTION_ACTIVATE;
            case AccessibilityNodeInfoCompat.ACTION_LONG_CLICK -> ACTION_LONG_PRESS;
            case AccessibilityNodeInfoCompat.ACTION_SCROLL_FORWARD -> element.canPage() ? ACTION_SCROLL_FORWARD : ACTION_INCREMENT;
            case AccessibilityNodeInfoCompat.ACTION_SCROLL_BACKWARD -> element.canPage() ? ACTION_SCROLL_BACKWARD : ACTION_DECREMENT;
            default -> action == AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_SHOW_ON_SCREEN.getId() ? ACTION_SCROLL_INTO_VIEW : 0;
        };
        if ((element.actions & engineAction) == 0) {
            return false;
        }

        nativePerform(element.id, engineAction, 0, 0, null);
        return true;
    }

    // A selection without its arguments clears it, as the services ask of a text view, which leaves the caret at the start of the selection.
    private boolean select(Element element, @Nullable Bundle arguments) {
        if ((element.actions & ACTION_SET_SELECTION) == 0) {
            return false;
        }

        int caret = element.toUnits(element.selectionStart);
        int start = arguments != null ? arguments.getInt(AccessibilityNodeInfoCompat.ACTION_ARGUMENT_SELECTION_START_INT, caret) : caret;
        int end = arguments != null ? arguments.getInt(AccessibilityNodeInfoCompat.ACTION_ARGUMENT_SELECTION_END_INT, start) : caret;
        int first = element.toCharacter(Math.min(start, end));
        int last = element.toCharacter(Math.max(start, end));
        nativePerform(element.id, ACTION_SET_SELECTION, first, last, null);
        return true;
    }

    private boolean replaceText(Element element, @Nullable Bundle arguments) {
        if ((element.actions & ACTION_REPLACE_TEXT) == 0) {
            return false;
        }

        CharSequence given = arguments != null ? arguments.getCharSequence(AccessibilityNodeInfoCompat.ACTION_ARGUMENT_SET_TEXT_CHARSEQUENCE) : null;
        String text = given != null ? given.toString() : "";
        nativePerform(element.id, ACTION_REPLACE_TEXT, 0, element.characterCount(), text.getBytes(StandardCharsets.UTF_8));
        return true;
    }

    // A move goes from where the reader stands to the next or the previous character, word or line, which the services hear as the part of the value that it passed. In an element that takes a selection the caret moves along, or the selection grows when the service asks to extend it, and in another element the reader keeps its place for the next move.
    private boolean traverse(int virtualViewId, Element element, int action, @Nullable Bundle arguments) {
        int granularity = arguments != null ? arguments.getInt(AccessibilityNodeInfoCompat.ACTION_ARGUMENT_MOVEMENT_GRANULARITY_INT) : 0;
        boolean extend = arguments != null && arguments.getBoolean(AccessibilityNodeInfoCompat.ACTION_ARGUMENT_EXTEND_SELECTION_BOOLEAN);
        int[] starts = switch (granularity) {
            case AccessibilityNodeInfoCompat.MOVEMENT_GRANULARITY_CHARACTER -> null;
            case AccessibilityNodeInfoCompat.MOVEMENT_GRANULARITY_WORD -> element.wordStarts;
            case AccessibilityNodeInfoCompat.MOVEMENT_GRANULARITY_LINE -> element.lineStarts;
            default -> new int[0];
        };
        if (starts != null && starts.length == 0) {
            return false;
        }

        boolean selects = (element.actions & ACTION_SET_SELECTION) != 0;
        boolean forward = action == AccessibilityNodeInfoCompat.ACTION_NEXT_AT_MOVEMENT_GRANULARITY;
        int place = selects ? element.selectionEnd : Math.min(readingPlaces.getOrDefault(element.id, forward ? 0 : element.characterCount()), element.characterCount());
        int[] segment = forward ? findNext(element, starts, place) : findPrevious(element, starts, place);
        if (segment == null) {
            return false;
        }

        int reached = forward ? segment[1] : segment[0];
        if (selects) {
            int anchor = extend ? element.selectionStart : reached;
            nativePerform(element.id, ACTION_SET_SELECTION, Math.min(anchor, reached), Math.max(anchor, reached), null);
        } else {
            readingPlaces.put(element.id, reached);
        }

        traversal = new Traversal(virtualViewId, action, granularity, element.toUnits(segment[0]), element.toUnits(segment[1]));
        sendEventForVirtualView(virtualViewId, AccessibilityEvent.TYPE_VIEW_TEXT_TRAVERSED_AT_MOVEMENT_GRANULARITY);
        traversal = null;
        return true;
    }

    // The next character, or the next word or line from its start to its end without the blanks after it, that starts at the place or after it.
    @Nullable
    private static int[] findNext(Element element, @Nullable int[] starts, int place) {
        if (starts == null) {
            return place < element.characterCount() ? new int[] {place, place + 1} : null;
        }

        for (int index = 0; index < starts.length; ++index) {
            if (starts[index] >= place) {
                return trim(element, starts[index], index + 1 < starts.length ? starts[index + 1] : element.characterCount());
            }
        }

        return null;
    }

    // The previous character, or the last word or line whose start lies before the place, from its start to its end without the blanks after it.
    @Nullable
    private static int[] findPrevious(Element element, @Nullable int[] starts, int place) {
        if (starts == null) {
            return place > 0 ? new int[] {place - 1, place} : null;
        }

        for (int index = starts.length - 1; index >= 0; --index) {
            if (starts[index] < place) {
                return trim(element, starts[index], index + 1 < starts.length ? starts[index + 1] : element.characterCount());
            }
        }

        return null;
    }

    private static int[] trim(Element element, int start, int end) {
        int last = end;
        while (last > start + 1 && element.isBlank(last - 1)) {
            --last;
        }

        return new int[] {start, last};
    }

    // A service that moves its accessibility focus to an element moves the focus of the UI there. The helper also tells a view that lost the input focus as focused, which a screen reader follows back to it, so that event tells a change of the view instead, as a view of Android does.
    @Override
    protected void onPopulateEventForVirtualView(int virtualViewId, @NonNull AccessibilityEvent event) {
        if (event.getEventType() == AccessibilityEvent.TYPE_VIEW_FOCUSED && virtualViewId != getKeyboardFocusedVirtualViewId()) {
            event.setEventType(AccessibilityEvent.TYPE_WINDOW_CONTENT_CHANGED);
            event.setContentChangeTypes(AccessibilityEvent.CONTENT_CHANGE_TYPE_UNDEFINED);
        }

        Element element = latest.findByVirtualId(virtualViewId);
        if (element == null) {
            return;
        }

        event.setContentDescription(element.label);
        if (event.getEventType() == AccessibilityEvent.TYPE_VIEW_SCROLLED) {
            event.setScrollable(element.canPage());
            event.setScrollX(Math.round(element.offsetX));
            event.setScrollY(Math.round(element.offsetY));
            int[] items = latest.findShownItems(element);
            if (items != null) {
                event.setItemCount(element.itemCount);
                event.setFromIndex(items[0] - 1);
                event.setToIndex(items[1] - 1);
            }

            return;
        }

        if (traversal != null && traversal.virtualViewId == virtualViewId && event.getEventType() == AccessibilityEvent.TYPE_VIEW_TEXT_TRAVERSED_AT_MOVEMENT_GRANULARITY) {
            event.getText().add(element.value);
            event.setAction(traversal.action);
            event.setMovementGranularity(traversal.granularity);
            event.setFromIndex(traversal.from);
            event.setToIndex(traversal.to);
            return;
        }

        if (event.getEventType() == AccessibilityEvent.TYPE_VIEW_ACCESSIBILITY_FOCUSED) {
            askForFocus(element);
        }
    }

    // Services read the bounds of a node on the screen, so the bounds in the view move by where the view lies on the screen, as the helper moves bounds in the parent.
    private void setBounds(AccessibilityNodeInfoCompat node, Rect bounds) {
        view.getLocationOnScreen(location);
        bounds.offset(location[0] - view.getScrollX(), location[1] - view.getScrollY());
        node.setBoundsInScreen(bounds);
    }

    private static String classOf(Element element) {
        return switch (element.role) {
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
            case "scrollArea" -> (element.states & SIDEWAYS) != 0 ? "android.widget.HorizontalScrollView" : "android.widget.ScrollView";
            case "tabList" -> "android.widget.TabWidget";
            case "text", "heading", "alert", "link" -> "android.widget.TextView";
            default -> "android.view.ViewGroup";
        };
    }

    private static native void nativeWanted(boolean wanted);

    private static native void nativeOutputsWanted(boolean wanted);

    private static native void nativePerform(long element, int action, int selectionStart, int selectionEnd, @Nullable byte[] text);
}
