struct as_kb_entry {
	struct wl_list link;
	struct wlr_keyboard *kb;
	struct wl_listener destroy;
};

static struct autoswitch_state autoswitch;
static uint32_t autoswitch_bs_msec;
static uint8_t autoswitch_bs_down;
static uint32_t autoswitch_swallow_release;
static struct wl_list autoswitch_kbs;

static void
autoswitch_reset_all(void)
{
	autoswitch_swallow_release = 0;
	autoswitch_bs_down = 0;
	autoswitch_bs_msec = 0;
	autoswitch.last_word_len = 0;
	autoswitch_reset(&autoswitch);
	autoswitch_clear_revert(&autoswitch);
}

static int
autoswitch_excl_paths(char *dir, size_t dir_sz, char *path, size_t path_sz)
{
	const char *xdg;
	const char *home;

	xdg = getenv("XDG_DATA_HOME");
	if (xdg && xdg[0]) {
		if (snprintf(dir, dir_sz, "%s/dwl-autoswitch", xdg) >= (int)dir_sz)
			return 0;
	} else {
		home = getenv("HOME");
		if (!home || !home[0])
			return 0;
		if (snprintf(dir, dir_sz, "%s/.local/share/dwl-autoswitch", home) >= (int)dir_sz)
			return 0;
	}
	return snprintf(path, path_sz, "%s/exclusions.bin", dir) < (int)path_sz;
}

static void
autoswitch_mkdir_p(const char *dir)
{
	char tmp[512];
	char *p;
	size_t len;

	len = strlen(dir);
	if (!len || len >= sizeof(tmp))
		return;
	memcpy(tmp, dir, len + 1);
	for (p = tmp + 1; *p; p++) {
		if (*p == '/') {
			*p = '\0';
			mkdir(tmp, 0700);
			*p = '/';
		}
	}
	mkdir(tmp, 0700);
}

static void
autoswitch_init_excl(void)
{
	char dir[512];
	char path[544];
	FILE *fp;
	long sz;
	uint32_t h;

	if (!autoswitch_excl_paths(dir, sizeof(dir), path, sizeof(path)))
		return;
	if (!(fp = fopen(path, "rb")))
		return;
	if (fseek(fp, 0, SEEK_END)) {
		fclose(fp);
		return;
	}
	sz = ftell(fp);
	if (sz <= 0 || sz > (1L << 20) || (sz % (long)sizeof(uint32_t))) {
		fclose(fp);
		return;
	}
	rewind(fp);
	while (fread(&h, sizeof(h), 1, fp) == 1)
		autoswitch_excl_add(&autoswitch, h);
	fclose(fp);
}

static void
autoswitch_save_excl(void)
{
	char dir[512];
	char path[544];
	char tmp[560];
	FILE *fp;

	if (!autoswitch_excl_paths(dir, sizeof(dir), path, sizeof(path)))
		return;
	autoswitch_mkdir_p(dir);
	if (snprintf(tmp, sizeof(tmp), "%s/exclusions.bin.tmp", dir) >= (int)sizeof(tmp))
		return;
	if (!(fp = fopen(tmp, "wb")))
		return;
	if (autoswitch.excl_len > 0 && fwrite(autoswitch.excl, sizeof(uint32_t), autoswitch.excl_len, fp) != autoswitch.excl_len) {
		fclose(fp);
		unlink(tmp);
		return;
	}
	if (fclose(fp)) {
		unlink(tmp);
		return;
	}
	if (rename(tmp, path))
		unlink(tmp);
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
	if (!(entry = calloc(1, sizeof(*entry))))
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
		xkb_state_update_mask(entry->kb->xkb_state, entry->kb->modifiers.depressed, entry->kb->modifiers.latched, entry->kb->modifiers.locked, 0, 0, target_layout);
	}
	kb->modifiers.group = target_layout;
	xkb_state_update_mask(kb->xkb_state, kb->modifiers.depressed, kb->modifiers.latched, kb->modifiers.locked, 0, 0, target_layout);
	wlr_seat_set_keyboard(seat, kb);
	wlr_seat_keyboard_notify_modifiers(seat, &kb->modifiers);
}

static void
autoswitch_replay_keys(uint32_t time_msec, const struct as_key *buf, size_t len, uint32_t shift_mask, uint32_t *cur_depressed, struct wlr_keyboard_modifiers *mods)
{
	uint32_t want;
	size_t i;

	for (i = 0; i < len; i++) {
		want = buf[i].shifted ? shift_mask : 0;
		if (want != *cur_depressed) {
			mods->depressed = want;
			*cur_depressed = want;
			wlr_seat_keyboard_notify_modifiers(seat, mods);
		}
		wlr_seat_keyboard_notify_key(seat, time_msec, buf[i].keycode, WL_KEYBOARD_KEY_STATE_PRESSED);
		wlr_seat_keyboard_notify_key(seat, time_msec, buf[i].keycode, WL_KEYBOARD_KEY_STATE_RELEASED);
	}
}

static void
autoswitch_replay(struct wlr_keyboard *kb, uint32_t time_msec, size_t bs_count, const struct as_key *buf1, size_t len1, const struct as_key *buf2, size_t len2)
{
	struct wlr_keyboard_modifiers mods;
	xkb_mod_index_t shift_idx;
	uint32_t shift_mask = 0;
	uint32_t cur_depressed = 0;
	size_t i;

	if (!kb || !kb->keymap)
		return;
	autoswitch.replaying = 1;
	mods = kb->modifiers;
	shift_idx = xkb_keymap_mod_get_index(kb->keymap, XKB_MOD_NAME_SHIFT);
	if (shift_idx != XKB_MOD_INVALID)
		shift_mask = 1U << shift_idx;

	wlr_seat_set_keyboard(seat, kb);
	if (mods.depressed != 0 || mods.latched != 0) {
		mods.depressed = 0;
		mods.latched = 0;
		wlr_seat_keyboard_notify_modifiers(seat, &mods);
	}
	for (i = 0; i < bs_count; i++) {
		wlr_seat_keyboard_notify_key(seat, time_msec, KEY_BACKSPACE, WL_KEYBOARD_KEY_STATE_PRESSED);
		wlr_seat_keyboard_notify_key(seat, time_msec, KEY_BACKSPACE, WL_KEYBOARD_KEY_STATE_RELEASED);
	}
	if (buf1 && len1 > 0)
		autoswitch_replay_keys(time_msec, buf1, len1, shift_mask, &cur_depressed, &mods);
	if (buf2 && len2 > 0)
		autoswitch_replay_keys(time_msec, buf2, len2, shift_mask, &cur_depressed, &mods);
	if (cur_depressed != kb->modifiers.depressed || kb->modifiers.latched != 0)
		wlr_seat_keyboard_notify_modifiers(seat, &kb->modifiers);
	autoswitch.replaying = 0;
}

static int
autoswitch_is_tracked_key(uint32_t keycode)
{
	return as_lookup_key(keycode) || (keycode >= KEY_1 && keycode <= KEY_EQUAL) || keycode == KEY_BACKSLASH || keycode == KEY_SLASH;
}

static int
autoswitch_handle_boundary(KeyboardGroup *group, struct wlr_keyboard *kb, struct wlr_keyboard_key_event *event)
{
	uint32_t eff_layout;

	eff_layout = xkb_state_serialize_layout(kb->xkb_state, XKB_STATE_LAYOUT_EFFECTIVE);
	if (eff_layout > 1) {
		autoswitch_reset_all();
		return 0;
	}
	if (!autoswitch_on_boundary(&autoswitch, event->keycode, (group->mods & WLR_MODIFIER_SHIFT) != 0, eff_layout))
		return 0;
	autoswitch_swallow_release = event->keycode;
	autoswitch_set_layout(kb, eff_layout ^ 1);
	autoswitch_replay(kb, event->time_msec, autoswitch.last_switch.len - 1, autoswitch.last_switch.keys, autoswitch.last_switch.len, NULL, 0);
	return 1;
}

static void
autoswitch_handle_char(KeyboardGroup *group, struct wlr_keyboard *kb, uint32_t keycode)
{
	uint32_t eff_layout;
	xkb_mod_index_t caps_idx;
	uint8_t shifted;
	uint8_t caps_locked;

	eff_layout = xkb_state_serialize_layout(kb->xkb_state, XKB_STATE_LAYOUT_EFFECTIVE);
	if (eff_layout > 1) {
		autoswitch_reset_all();
		return;
	}
	shifted = (group->mods & WLR_MODIFIER_SHIFT) != 0;
	caps_idx = xkb_keymap_mod_get_index(kb->keymap, XKB_MOD_NAME_CAPS);
	caps_locked = (caps_idx != XKB_MOD_INVALID) && ((kb->modifiers.locked & (1U << caps_idx)) != 0);
	autoswitch_push_char(&autoswitch, keycode, shifted, shifted ^ caps_locked, eff_layout);
}

static int
autoswitch_bs_repeated(const struct wlr_keyboard *kb, uint32_t time_msec)
{
	return autoswitch_bs_down && kb->repeat_info.delay > 0 && (time_msec - autoswitch_bs_msec) >= (uint32_t)kb->repeat_info.delay;
}

static int
autoswitch_handle_key(KeyboardGroup *group, struct wlr_keyboard_key_event *event)
{
	struct wlr_keyboard *kb;

	if (locked || autoswitch.replaying)
		return 0;
	kb = &group->wlr_group->keyboard;
	if (event->state == WL_KEYBOARD_KEY_STATE_RELEASED && autoswitch_swallow_release && event->keycode == autoswitch_swallow_release) {
		autoswitch_swallow_release = 0;
		return 1;
	}
	if (!kb->xkb_state || !kb->keymap) {
		autoswitch_reset_all();
		return 0;
	}
	if (event->keycode == KEY_BACKSPACE && event->state == WL_KEYBOARD_KEY_STATE_RELEASED) {
		if (autoswitch_bs_repeated(kb, event->time_msec))
			autoswitch_reset_all();
		else
			autoswitch_bs_down = 0;
		return 0;
	}
	if (event->state != WL_KEYBOARD_KEY_STATE_PRESSED)
		return 0;
	if (group->mods & (WLR_MODIFIER_CTRL | WLR_MODIFIER_ALT | WLR_MODIFIER_LOGO)) {
		autoswitch_reset_all();
		return 0;
	}
	if (event->keycode == KEY_BACKSPACE) {
		autoswitch_bs_down = 1;
		autoswitch_bs_msec = event->time_msec;
		autoswitch_pop_backspace(&autoswitch);
		return 0;
	}
	if (autoswitch_bs_repeated(kb, event->time_msec))
		autoswitch_reset_all();
	if (event->keycode == KEY_SPACE || event->keycode == KEY_ENTER)
		return autoswitch_handle_boundary(group, kb, event);
	if (event->keycode == KEY_LEFTSHIFT || event->keycode == KEY_RIGHTSHIFT || event->keycode == KEY_CAPSLOCK)
		return 0;
	if (autoswitch_is_tracked_key(event->keycode))
		autoswitch_handle_char(group, kb, event->keycode);
	else
		autoswitch_reset_all();
	return 0;
}

void
revertautoswitch(const Arg *arg)
{
	struct wlr_keyboard *kb;
	struct timespec ts;
	struct autoswitch_f11_op op;
	uint32_t eff_layout;
	uint32_t now_msec;

	(void)arg;
	if (locked || autoswitch.replaying || !kb_group)
		return;
	kb = &kb_group->wlr_group->keyboard;
	if (!kb->xkb_state || !kb->keymap)
		return;
	eff_layout = xkb_state_serialize_layout(kb->xkb_state, XKB_STATE_LAYOUT_EFFECTIVE);
	if (eff_layout > 1)
		return;
	if (!autoswitch_f11(&autoswitch, eff_layout, &op))
		return;
	autoswitch_swallow_release = 0;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	now_msec = (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
	autoswitch_set_layout(kb, op.target_layout);
	autoswitch_replay(kb, now_msec, op.bs_count, op.keys, op.len, op.tail, op.tail_len);
	if (op.excl_changed)
		autoswitch_save_excl();
}
