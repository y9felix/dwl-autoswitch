struct as_kb_entry {
	struct wl_list link;
	struct wlr_keyboard *kb;
	struct wl_listener destroy;
};

static struct autoswitch_state autoswitch;
static uint32_t autoswitch_bs_msec;
static uint32_t autoswitch_swallow_release;
static struct wl_list autoswitch_kbs;

static void
autoswitch_reset_all(void)
{
	autoswitch_swallow_release = 0;
	autoswitch_reset(&autoswitch);
	autoswitch_clear_revert(&autoswitch);
}

static void
autoswitch_kb_destroy(struct wl_listener *listener, void *data)
{
	struct as_kb_entry *entry;

	(void)data;
	entry = wl_container_of(listener, entry, destroy);
	wl_list_remove(&entry->destroy.link);
	wl_list_remove(&entry->link);
	free(entry);
}

static void
autoswitch_add_kb(struct wlr_keyboard *kb)
{
	struct as_kb_entry *entry;

	if (!autoswitch_kbs.next)
		wl_list_init(&autoswitch_kbs);
	if (!kb)
		return;
	entry = calloc(1, sizeof(*entry));
	if (!entry)
		return;
	entry->kb = kb;
	entry->destroy.notify = autoswitch_kb_destroy;
	wl_signal_add(&kb->base.events.destroy, &entry->destroy);
	wl_list_insert(&autoswitch_kbs, &entry->link);
}

static void
autoswitch_set_layout(struct wlr_keyboard *kb, uint32_t target_layout)
{
	struct as_kb_entry *entry;

	if (!kb || !kb->xkb_state)
		return;
	if (!autoswitch_kbs.next)
		wl_list_init(&autoswitch_kbs);
	wl_list_for_each(entry, &autoswitch_kbs, link) {
		if (!entry->kb->xkb_state)
			continue;
		entry->kb->modifiers.group = target_layout;
		xkb_state_update_mask(entry->kb->xkb_state,
				entry->kb->modifiers.depressed,
				entry->kb->modifiers.latched,
				entry->kb->modifiers.locked,
				0, 0, target_layout);
	}
	kb->modifiers.group = target_layout;
	xkb_state_update_mask(kb->xkb_state, kb->modifiers.depressed,
			kb->modifiers.latched, kb->modifiers.locked,
			0, 0, target_layout);
	wlr_seat_set_keyboard(seat, kb);
	wlr_seat_keyboard_notify_modifiers(seat, &kb->modifiers);
}

static void
autoswitch_replay(struct wlr_keyboard *kb, uint32_t time_msec, size_t bs_count,
		const struct as_key *buf, size_t len)
{
	struct wlr_keyboard_modifiers mods;
	xkb_mod_index_t shift_idx;
	uint32_t shift_mask = 0;
	uint32_t base_depressed;
	uint32_t cur_depressed;
	uint32_t want;
	size_t i;

	autoswitch.replaying = 1;
	mods = kb->modifiers;
	shift_idx = xkb_keymap_mod_get_index(kb->keymap, XKB_MOD_NAME_SHIFT);
	if (shift_idx != XKB_MOD_INVALID)
		shift_mask = 1U << shift_idx;
	base_depressed = mods.depressed & ~shift_mask;
	cur_depressed = mods.depressed;

	wlr_seat_set_keyboard(seat, kb);
	if (cur_depressed != base_depressed) {
		mods.depressed = base_depressed;
		cur_depressed = base_depressed;
		wlr_seat_keyboard_notify_modifiers(seat, &mods);
	}
	for (i = 0; i < bs_count; i++) {
		wlr_seat_keyboard_notify_key(seat, time_msec, KEY_BACKSPACE,
				WL_KEYBOARD_KEY_STATE_PRESSED);
		wlr_seat_keyboard_notify_key(seat, time_msec, KEY_BACKSPACE,
				WL_KEYBOARD_KEY_STATE_RELEASED);
	}
	for (i = 0; i < len; i++) {
		want = base_depressed | (buf[i].shifted ? shift_mask : 0);
		if (want != cur_depressed) {
			mods.depressed = want;
			cur_depressed = want;
			wlr_seat_keyboard_notify_modifiers(seat, &mods);
		}
		wlr_seat_keyboard_notify_key(seat, time_msec, buf[i].keycode,
				WL_KEYBOARD_KEY_STATE_PRESSED);
		wlr_seat_keyboard_notify_key(seat, time_msec, buf[i].keycode,
				WL_KEYBOARD_KEY_STATE_RELEASED);
	}
	if (cur_depressed != kb->modifiers.depressed)
		wlr_seat_keyboard_notify_modifiers(seat, &kb->modifiers);
	autoswitch.replaying = 0;
}

static int
autoswitch_handle_key(KeyboardGroup *group, struct wlr_keyboard_key_event *event)
{
	struct wlr_keyboard *kb = &group->wlr_group->keyboard;
	uint32_t eff_layout;
	xkb_mod_index_t caps_idx;
	uint8_t shifted;
	uint8_t caps_locked;

	if (locked || autoswitch.replaying)
		return 0;

	if (event->state == WL_KEYBOARD_KEY_STATE_RELEASED &&
			autoswitch_swallow_release &&
			event->keycode == autoswitch_swallow_release) {
		autoswitch_swallow_release = 0;
		return 1;
	}

	if (event->keycode == KEY_BACKSPACE &&
			event->state == WL_KEYBOARD_KEY_STATE_RELEASED) {
		if (autoswitch_bs_msec && kb->repeat_info.delay > 0 &&
				(event->time_msec - autoswitch_bs_msec) >=
				(uint32_t)kb->repeat_info.delay) {
			autoswitch_reset_all();
		}
		autoswitch_bs_msec = 0;
		return 0;
	}
	if (event->state != WL_KEYBOARD_KEY_STATE_PRESSED)
		return 0;

	if (group->mods & (WLR_MODIFIER_CTRL | WLR_MODIFIER_ALT |
			WLR_MODIFIER_LOGO)) {
		autoswitch_reset_all();
		return 0;
	}
	if (event->keycode == KEY_BACKSPACE) {
		autoswitch_bs_msec = event->time_msec;
		autoswitch_pop_backspace(&autoswitch);
		return 0;
	}
	if (event->keycode == KEY_SPACE || event->keycode == KEY_ENTER) {
		eff_layout = xkb_state_serialize_layout(kb->xkb_state,
				XKB_STATE_LAYOUT_EFFECTIVE);
		if (autoswitch_on_boundary(&autoswitch, event->keycode,
				(group->mods & WLR_MODIFIER_SHIFT) != 0,
				eff_layout)) {
			autoswitch_swallow_release = event->keycode;
			autoswitch_set_layout(kb, eff_layout ^ 1);
			autoswitch_replay(kb, event->time_msec,
					autoswitch.last_switch.len - 1,
					autoswitch.last_switch.keys,
					autoswitch.last_switch.len);
			return 1;
		}
		return 0;
	}
	if (event->keycode == KEY_LEFTSHIFT ||
			event->keycode == KEY_RIGHTSHIFT ||
			event->keycode == KEY_CAPSLOCK)
		return 0;

	if (as_lookup_key(event->keycode) ||
			(event->keycode >= KEY_1 &&
			event->keycode <= KEY_EQUAL) ||
			event->keycode == KEY_BACKSLASH ||
			event->keycode == KEY_SLASH) {
		eff_layout = xkb_state_serialize_layout(kb->xkb_state,
				XKB_STATE_LAYOUT_EFFECTIVE);
		shifted = (group->mods & WLR_MODIFIER_SHIFT) != 0;
		caps_idx = xkb_keymap_mod_get_index(kb->keymap,
				XKB_MOD_NAME_CAPS);
		caps_locked = (caps_idx != XKB_MOD_INVALID) &&
				((kb->modifiers.locked & (1U << caps_idx)) != 0);
		autoswitch_push_char(&autoswitch, event->keycode,
				shifted, shifted ^ caps_locked, eff_layout);
	} else {
		autoswitch_reset_all();
	}
	return 0;
}

void
revertautoswitch(const Arg *arg)
{
	struct wlr_keyboard *kb;
	struct timespec ts;
	uint32_t now_msec;

	(void)arg;
	if (!autoswitch.last_switch.valid || !kb_group)
		return;
	kb = &kb_group->wlr_group->keyboard;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	now_msec = (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
	autoswitch_set_layout(kb, autoswitch.last_switch.orig_layout);
	autoswitch_replay(kb, now_msec, autoswitch.last_switch.len,
			autoswitch.last_switch.keys, autoswitch.last_switch.len);
	autoswitch_record_revert(&autoswitch);
	autoswitch_clear_revert(&autoswitch);
}
