package dev.haylen;

import android.graphics.Rect;
import android.view.ActionMode;
import android.view.Menu;
import android.view.MenuItem;
import android.view.View;

// The floating edit menu of the system over a text field of the engine, with the commands that the field offers. The command that the person picks goes back to the engine, which carries it out on the field, and the menu closes.
final class HaylenEditMenu {
    // The commands follow the order of `TextInput::EditCommand` in `haylen/platform/TextInput.hpp`.
    private static final int[] TITLES = {android.R.string.cut, android.R.string.copy, android.R.string.paste, android.R.string.selectAll};

    private final View anchor;
    private ActionMode mode;

    HaylenEditMenu(View anchor) {
        this.anchor = anchor;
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
                nativeTextCommand(field, item.getItemId());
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
