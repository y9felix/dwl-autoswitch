struct kb_entry {
	struct wl_list link;
	struct wl_listener destroy;
	struct wlr_keyboard *kb;
};

static struct autoswitch_state as_state;
static struct wl_list as_kbs = { &as_kbs, &as_kbs };
static uint32_t as_held_msec;
static uint32_t as_held_key;
static uint32_t as_swallow_release;
static uint8_t as_held_down;
static uint8_t as_replaying;

static int
excl_paths(char *dir, size_t dir_sz, char *path, size_t path_sz)
{
	const char *xdg;
	const char *home;
	int n;

	xdg = getenv("XDG_DATA_HOME");
	if (xdg && xdg[0] != '\0') {
		n = snprintf(dir, dir_sz, "%s/dwl-autoswitch", xdg);
	} else {
		home = getenv("HOME");
		if (!home || home[0] == '\0')
			return 0;
		n = snprintf(dir, dir_sz, "%s/.local/share/dwl-autoswitch", home);
	}
	if (n < 0 || (size_t)n >= dir_sz)
		return 0;
	n = snprintf(path, path_sz, "%s/exclusions.bin", dir);
	return n >= 0 && (size_t)n < path_sz;
}

static void
mkdir_p(const char *dir)
{
	char tmp[512];
	char *p;
	size_t len;

	len = strlen(dir);
	if (!len || len >= sizeof(tmp))
		return;
	memcpy(tmp, dir, len + 1);
	for (p = tmp + 1; *p != '\0'; p++) {
		if (*p == '/') {
			*p = '\0';
			mkdir(tmp, 0700);
			*p = '/';
		}
	}
	mkdir(tmp, 0700);
}

static void
save_excl(void)
{
	char dir[512];
	char path[544];
	char tmp[560];
	FILE *fp;
	int n;

	if (!excl_paths(dir, sizeof(dir), path, sizeof(path)))
		return;
	mkdir_p(dir);
	n = snprintf(tmp, sizeof(tmp), "%s.tmp", path);
	if (n < 0 || (size_t)n >= sizeof(tmp))
		return;
	if (!(fp = fopen(tmp, "wb")))
		return;
	if (as_state.excl_len > 0 && fwrite(as_state.excl, sizeof(uint32_t), as_state.excl_len, fp) != as_state.excl_len)
		goto close_unlink;
	if (fflush(fp) || ferror(fp) || fsync(fileno(fp)) < 0)
		goto close_unlink;
	if (fclose(fp))
		goto unlink_tmp;
	if (rename(tmp, path) < 0)
		goto unlink_tmp;
	return;
close_unlink:
	fclose(fp);
unlink_tmp:
	unlink(tmp);
}

static void
kb_destroy(struct wl_listener *listener, void *data)
{
	struct kb_entry *entry;

	(void)data;
	entry = wl_container_of(listener, entry, destroy);
	wl_list_remove(&entry->destroy.link);
	wl_list_remove(&entry->link);
	free(entry);
}

static void
set_layout(struct wlr_seat *target_seat, struct wlr_keyboard *kb, uint32_t target_layout)
{
	struct kb_entry *entry;

	if (!kb || !kb->xkb_state)
		return;
	wl_list_for_each(entry, &as_kbs, link) {
		if (!entry->kb->xkb_state)
			continue;
		entry->kb->modifiers.group = target_layout;
		xkb_state_update_mask(entry->kb->xkb_state, entry->kb->modifiers.depressed, entry->kb->modifiers.latched, entry->kb->modifiers.locked, 0, 0, target_layout);
	}
	kb->modifiers.group = target_layout;
	xkb_state_update_mask(kb->xkb_state, kb->modifiers.depressed, kb->modifiers.latched, kb->modifiers.locked, 0, 0, target_layout);
	wlr_seat_set_keyboard(target_seat, kb);
	wlr_seat_keyboard_notify_modifiers(target_seat, &kb->modifiers);
}

static void
replay_keys(struct wlr_seat *target_seat, uint32_t time_msec, const struct as_key *buf, size_t len, uint32_t shift_mask, uint32_t *cur_depressed, struct wlr_keyboard_modifiers *mods)
{
	uint32_t want;
	size_t i;

	for (i = 0; i < len; i++) {
		want = buf[i].shifted ? shift_mask : 0;
		if (want != *cur_depressed) {
			mods->depressed = want;
			*cur_depressed = want;
			wlr_seat_keyboard_notify_modifiers(target_seat, mods);
		}
		wlr_seat_keyboard_notify_key(target_seat, time_msec, buf[i].keycode, WL_KEYBOARD_KEY_STATE_PRESSED);
		wlr_seat_keyboard_notify_key(target_seat, time_msec, buf[i].keycode, WL_KEYBOARD_KEY_STATE_RELEASED);
	}
}

static void
replay(struct wlr_seat *target_seat, struct wlr_keyboard *kb, uint32_t time_msec, size_t bs_count, const struct as_key *buf1, size_t len1, const struct as_key *buf2, size_t len2)
{
	struct wlr_keyboard_modifiers mods;
	xkb_mod_index_t shift_idx;
	uint32_t shift_mask = 0;
	uint32_t cur_depressed = 0;
	size_t i;

	if (!kb || !kb->keymap)
		return;
	as_replaying = 1;
	mods = kb->modifiers;
	shift_idx = xkb_keymap_mod_get_index(kb->keymap, XKB_MOD_NAME_SHIFT);
	if (shift_idx != XKB_MOD_INVALID)
		shift_mask = 1U << shift_idx;
	wlr_seat_set_keyboard(target_seat, kb);
	if (mods.depressed != 0 || mods.latched != 0) {
		mods.depressed = 0;
		mods.latched = 0;
		wlr_seat_keyboard_notify_modifiers(target_seat, &mods);
	}
	for (i = 0; i < bs_count; i++) {
		wlr_seat_keyboard_notify_key(target_seat, time_msec, KEY_BACKSPACE, WL_KEYBOARD_KEY_STATE_PRESSED);
		wlr_seat_keyboard_notify_key(target_seat, time_msec, KEY_BACKSPACE, WL_KEYBOARD_KEY_STATE_RELEASED);
	}
	if (buf1 && len1 > 0)
		replay_keys(target_seat, time_msec, buf1, len1, shift_mask, &cur_depressed, &mods);
	if (buf2 && len2 > 0)
		replay_keys(target_seat, time_msec, buf2, len2, shift_mask, &cur_depressed, &mods);
	if (cur_depressed != kb->modifiers.depressed || kb->modifiers.latched != 0)
		wlr_seat_keyboard_notify_modifiers(target_seat, &kb->modifiers);
	as_replaying = 0;
}

static int
key_repeated(const struct wlr_keyboard *kb, uint32_t time_msec)
{
	return as_held_down && kb->repeat_info.delay > 0 && (time_msec - as_held_msec) >= (uint32_t)kb->repeat_info.delay;
}

static int
handle_boundary(struct wlr_seat *target_seat, struct wlr_keyboard *kb, uint32_t mods, const struct wlr_keyboard_key_event *event, uint32_t eff_layout)
{
	if (!autoswitch_on_boundary(&as_state, event->keycode, (mods & WLR_MODIFIER_SHIFT) != 0, eff_layout))
		return 0;
	as_swallow_release = event->keycode;
	set_layout(target_seat, kb, eff_layout ^ 1U);
	replay(target_seat, kb, event->time_msec, as_state.last_switch.len - 1, as_state.last_switch.keys, as_state.last_switch.len, NULL, 0);
	return 1;
}

static void
handle_char(const struct wlr_keyboard *kb, uint32_t mods, uint32_t keycode, uint32_t eff_layout)
{
	xkb_mod_index_t caps_idx;
	uint8_t shifted;
	uint8_t caps_locked;

	shifted = (mods & WLR_MODIFIER_SHIFT) != 0;
	caps_idx = xkb_keymap_mod_get_index(kb->keymap, XKB_MOD_NAME_CAPS);
	caps_locked = (caps_idx != XKB_MOD_INVALID) && ((kb->modifiers.locked & (1U << caps_idx)) != 0);
	autoswitch_push_char(&as_state, keycode, shifted, shifted ^ caps_locked, eff_layout);
}

static void
dwl_autoswitch_init(void)
{
	char dir[512];
	char path[544];
	struct stat sb;
	FILE *fp;
	uint32_t h;

	if (!excl_paths(dir, sizeof(dir), path, sizeof(path)))
		return;
	if (!(fp = fopen(path, "rb")))
		return;
	if (fstat(fileno(fp), &sb) < 0 || !S_ISREG(sb.st_mode))
		goto close_file;
	if (sb.st_size <= 0 || sb.st_size > (1L << 20) || (sb.st_size % (long)sizeof(uint32_t)) != 0)
		goto close_file;
	while (fread(&h, sizeof(h), 1, fp) == 1)
		autoswitch_excl_add(&as_state, h);
close_file:
	fclose(fp);
}

static void
dwl_autoswitch_free(void)
{
	struct kb_entry *entry;

	autoswitch_free(&as_state);
	while (as_kbs.next != &as_kbs) {
		entry = wl_container_of(as_kbs.next, entry, link);
		wl_list_remove(&entry->destroy.link);
		wl_list_remove(&entry->link);
		free(entry);
	}
}

static void
dwl_autoswitch_reset(void)
{
	as_swallow_release = 0;
	as_held_down = 0;
	as_held_key = 0;
	as_held_msec = 0;
	autoswitch_reset(&as_state);
	autoswitch_clear_revert(&as_state);
}

static void
dwl_autoswitch_add_kb(struct wlr_keyboard *kb)
{
	struct kb_entry *entry;

	if (!kb)
		return;
	if (!(entry = calloc(1, sizeof(*entry))))
		return;
	entry->kb = kb;
	entry->destroy.notify = kb_destroy;
	wl_signal_add(&kb->base.events.destroy, &entry->destroy);
	wl_list_insert(&as_kbs, &entry->link);
}

static int
dwl_autoswitch_handle_key(struct wlr_seat *target_seat, struct wlr_keyboard *kb, uint32_t mods, const struct wlr_keyboard_key_event *event)
{
	uint32_t eff_layout;

	if (as_replaying)
		return 0;
	if (event->state == WL_KEYBOARD_KEY_STATE_RELEASED && as_swallow_release && event->keycode == as_swallow_release) {
		as_swallow_release = 0;
		return 1;
	}
	if (!kb || !kb->xkb_state || !kb->keymap) {
		dwl_autoswitch_reset();
		return 0;
	}
	if (event->state == WL_KEYBOARD_KEY_STATE_RELEASED) {
		if (as_held_down && event->keycode == as_held_key) {
			if (key_repeated(kb, event->time_msec))
				dwl_autoswitch_reset();
			else
				as_held_down = 0;
		}
		return 0;
	}
	if (event->state != WL_KEYBOARD_KEY_STATE_PRESSED)
		return 0;
	if (mods & (WLR_MODIFIER_CTRL | WLR_MODIFIER_ALT | WLR_MODIFIER_LOGO)) {
		dwl_autoswitch_reset();
		return 0;
	}
	if (event->keycode == KEY_LEFTSHIFT || event->keycode == KEY_RIGHTSHIFT || event->keycode == KEY_CAPSLOCK)
		return 0;
	if (key_repeated(kb, event->time_msec))
		dwl_autoswitch_reset();
	if (event->keycode == KEY_BACKSPACE) {
		as_held_down = 1;
		as_held_key = event->keycode;
		as_held_msec = event->time_msec;
		autoswitch_pop_backspace(&as_state);
		return 0;
	}
	eff_layout = xkb_state_serialize_layout(kb->xkb_state, XKB_STATE_LAYOUT_EFFECTIVE);
	if (eff_layout > AS_LAYOUT_RU) {
		dwl_autoswitch_reset();
		return 0;
	}
	if (event->keycode == KEY_SPACE || event->keycode == KEY_ENTER) {
		if (handle_boundary(target_seat, kb, mods, event, eff_layout)) {
			as_held_down = 0;
			return 1;
		}
		as_held_down = 1;
		as_held_key = event->keycode;
		as_held_msec = event->time_msec;
		return 0;
	}
	if (autoswitch_tracks_key(event->keycode)) {
		as_held_down = 1;
		as_held_key = event->keycode;
		as_held_msec = event->time_msec;
		handle_char(kb, mods, event->keycode, eff_layout);
	} else {
		dwl_autoswitch_reset();
	}
	return 0;
}

static void
dwl_autoswitch_revert(struct wlr_seat *target_seat, struct wlr_keyboard *kb)
{
	struct timespec ts;
	struct autoswitch_f11_op op;
	uint32_t eff_layout;
	uint32_t now_msec;

	if (as_replaying || !kb || !kb->xkb_state || !kb->keymap)
		return;
	eff_layout = xkb_state_serialize_layout(kb->xkb_state, XKB_STATE_LAYOUT_EFFECTIVE);
	if (eff_layout > AS_LAYOUT_RU)
		return;
	if (!autoswitch_f11(&as_state, eff_layout, &op))
		return;
	as_swallow_release = 0;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	now_msec = (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
	set_layout(target_seat, kb, op.target_layout);
	replay(target_seat, kb, now_msec, op.bs_count, op.keys, op.len, op.tail, op.tail_len);
	if (op.excl_changed)
		save_excl();
}
