package dev.haylen;

import android.graphics.Rect;
import android.view.ActionMode;
import android.view.Menu;
import android.view.MenuItem;
import android.view.View;
import java.util.function.LongFunction;

// The floating edit menu of the system over the text field of the engine that edits, with the commands that the field offers. Cut, copy and select all go back to the engine, which carries them out on the field. Paste is the paste of the hidden editor of the field, which reads the clipboard as a paste of a native field does and reaches the engine as the text that the editor reports. The menu closes once the person picks a command.
final class HaylenEditMenu {
    // The commands follow the order of `TextInput::EditCommand` in `haylen/platform/TextInput.hpp`.
    private static final int[] TITLES = {android.R.string.cut, android.R.string.copy, android.R.string.paste, android.R.string.selectAll};
    private static final int PASTE = 2;

    private final View anchor;
    private final LongFunction<HaylenEditText> editorOf;
    private ActionMode mode;

    // The editors are those of the field that edits, which the menu of that field pastes into.
    HaylenEditMenu(View anchor, LongFunction<HaylenEditText> editorOf) {
        this.anchor = anchor;
        this.editorOf = editorOf;
    }

    // Shows the menu over the target, in pixels of the window, in place of a menu that already shows.
    void show(long field, Rect target, int[] commands) {
        hide();
        mode = anchor.startActionMode(new ActionMode.Callback2() {
            @Override
            public boolean onCreateActionMode(ActionMode created, Menu menu) {
                for (int index = 0; index < commands.length; ++index) {
                    menu.add(Menu.NONE, commands[index], index, TITLES[commands[index]]);
                }

                return true;
            }

            @Override
            public boolean onPrepareActionMode(ActionMode prepared, Menu menu) {
                return false;
            }

            @Override
            public boolean onActionItemClicked(ActionMode clicked, MenuItem item) {
                if (item.getItemId() == PASTE) {
                    editorOf.apply(field).onTextContextMenuItem(android.R.id.paste);
                } else {
                    nativeTextCommand(field, item.getItemId());
                }

                clicked.finish();
                return true;
            }

            @Override
            public void onDestroyActionMode(ActionMode destroyed) {
                if (mode == destroyed) {
                    mode = null;
                }
            }

            @Override
            public void onGetContentRect(ActionMode shown, View view, Rect outRect) {
                outRect.set(target);
            }
        }, ActionMode.TYPE_FLOATING);
    }

    void hide() {
        if (mode != null) {
            mode.finish();
        }
    }

    private static native void nativeTextCommand(long field, int command);
}
