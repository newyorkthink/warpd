#include "warpd.h"

/*
 * X11 may forward an external desktop shortcut while warpd owns the keyboard.
 * The active sub-mode returns first; this flag then terminates the whole mode
 * session instead of dropping back into Normal Mode and grabbing the keyboard
 * again.
 */
int external_shortcut_exit_requested = 0;

int mode_loop(int initial_mode, int oneshot, int record_history)
{
	int mode = initial_mode;
	int rc = 0;
	struct input_event *ev = NULL;

	external_shortcut_exit_requested = 0;

	while (1) {
		int btn = 0;
		config_input_whitelist(NULL, 0);

		switch (mode) {
		case MODE_HISTORY:
			history_hint_mode();
			ev = NULL;
			mode = MODE_NORMAL;
			break;
		case MODE_HINTSPEC:
			hintspec_mode();
			break;
		case MODE_NORMAL:
			ev = normal_mode(ev, oneshot);

			if (config_input_match(ev, "history"))
				mode = MODE_HISTORY;
			else if (config_input_match(ev, "hint"))
				mode = MODE_HINT;
			else if (config_input_match(ev, "hint2"))
				mode = MODE_HINT2;
			else if (config_input_match(ev, "grid"))
				mode = MODE_GRID;
			else if (config_input_match(ev, "screen"))
				mode = MODE_SCREEN_SELECTION;
			else if (config_input_match(ev, "smart_hint"))
				mode = MODE_SMART_HINT;
			else if (config_input_match(ev, "scroll_hint"))
				mode = MODE_SCROLL_HINT;
			else if ((rc = config_input_match(ev, "oneshot_buttons")) || !ev) {
				goto exit;
			}
			else if (config_input_match(ev, "exit") || !ev) {
				rc = 0;
				goto exit;
			}

			break;
		case MODE_HINT2:
		case MODE_HINT:
			full_hint_mode(mode == MODE_HINT2);
			ev = NULL;
			mode = MODE_NORMAL;
			break;
		case MODE_GRID:
			ev = grid_mode();
			if (config_input_match(ev, "exit"))
				ev = NULL;
			mode = MODE_NORMAL;
			break;
		case MODE_SCREEN_SELECTION:
			screen_selection_mode();
			mode = MODE_NORMAL;
			ev = NULL;
			break;
		case MODE_SMART_HINT:
			smart_hint_mode();
			mode = MODE_NORMAL;
			ev = NULL;
			break;
		case MODE_SCROLL_HINT:
			scroll_hint_mode();
			mode = MODE_NORMAL;
			ev = NULL;
			break;
		}

		if (external_shortcut_exit_requested) {
			external_shortcut_exit_requested = 0;
			rc = 0;
			goto exit;
		}

		if (oneshot && (initial_mode != MODE_NORMAL || (btn = config_input_match(ev, "buttons")))) {
			int x, y;
			screen_t scr;

			platform->mouse_get_position(&scr, NULL, NULL);
			platform->mouse_get_position(NULL, &x, &y);

			if (record_history)
				histfile_add(x, y);

			if (mode == MODE_HINTSPEC)
				printf("%d %d %s\n", x, y, last_selected_hint);
			else
				printf("%d %d\n", x, y);

			return btn;
		}
	}

exit:
	return rc;
}
