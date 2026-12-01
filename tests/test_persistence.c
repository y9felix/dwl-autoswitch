#define _GNU_SOURCE
#include <linux/input-event-codes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static int fail_realloc;

static void *
test_realloc(void *ptr, size_t size)
{
	if (fail_realloc)
		return NULL;
	return realloc(ptr, size);
}

#define realloc test_realloc
#include "autoswitch.h"
#undef realloc

struct wl_list {
	struct wl_list *prev;
	struct wl_list *next;
};

struct wl_listener {
	struct wl_list link;
	void (*notify)(struct wl_listener *listener, void *data);
};

struct wl_signal {
	struct wl_list listener_list;
};

typedef uint32_t xkb_mod_index_t;

enum {
	XKB_STATE_LAYOUT_EFFECTIVE = 1,
	WL_KEYBOARD_KEY_STATE_RELEASED = 0,
	WL_KEYBOARD_KEY_STATE_PRESSED = 1,
	WLR_MODIFIER_SHIFT = 1U << 0,
	WLR_MODIFIER_CTRL = 1U << 2,
	WLR_MODIFIER_ALT = 1U << 3,
	WLR_MODIFIER_LOGO = 1U << 6
};

#define XKB_MOD_INVALID 0xffffffffU
#define XKB_MOD_NAME_SHIFT "Shift"
#define XKB_MOD_NAME_CAPS "Lock"

struct xkb_state {
	uint32_t group;
};

struct xkb_keymap {
	int dummy;
};

struct wlr_keyboard_modifiers {
	uint32_t depressed;
	uint32_t latched;
	uint32_t locked;
	uint32_t group;
};

struct wlr_keyboard_repeat_info {
	int32_t rate;
	int32_t delay;
};

struct wlr_input_device_events {
	struct wl_signal destroy;
};

struct wlr_input_device {
	struct wlr_input_device_events events;
};

struct wlr_keyboard {
	struct wlr_input_device base;
	struct xkb_keymap *keymap;
	struct xkb_state *xkb_state;
	struct wlr_keyboard_modifiers modifiers;
	struct wlr_keyboard_repeat_info repeat_info;
};

struct wlr_keyboard_group {
	struct wlr_keyboard keyboard;
};

struct wlr_keyboard_key_event {
	uint32_t time_msec;
	uint32_t keycode;
	uint32_t state;
};

struct wlr_seat {
	int dummy;
};

typedef struct {
	struct wlr_keyboard_group *wlr_group;
	uint32_t mods;
} KeyboardGroup;

typedef union {
	int i;
} Arg;

static struct wlr_seat *seat;
static KeyboardGroup *kb_group;
static int locked;
static int replay_key_events;
static uint32_t seat_depressed;
static uint32_t seat_latched;
static int replay_bad_mods;

static void
wl_list_init(struct wl_list *list)
{
	list->prev = list;
	list->next = list;
}

static void
wl_list_insert(struct wl_list *list, struct wl_list *elm)
{
	elm->prev = list;
	elm->next = list->next;
	list->next = elm;
	elm->next->prev = elm;
}

static void
wl_list_remove(struct wl_list *elm)
{
	elm->prev->next = elm->next;
	elm->next->prev = elm->prev;
	elm->next = NULL;
	elm->prev = NULL;
}

static void
wl_signal_add(struct wl_signal *signal, struct wl_listener *listener)
{
	wl_list_insert(signal->listener_list.prev, &listener->link);
}

static void
xkb_state_update_mask(struct xkb_state *state, uint32_t dep, uint32_t lat, uint32_t lck, uint32_t dg, uint32_t lg, uint32_t grp)
{
	(void)dep;
	(void)lat;
	(void)lck;
	(void)dg;
	(void)lg;
	state->group = grp;
}

static xkb_mod_index_t
xkb_keymap_mod_get_index(struct xkb_keymap *keymap, const char *name)
{
	(void)keymap;
	if (!strcmp(name, XKB_MOD_NAME_SHIFT))
		return 0;
	if (!strcmp(name, XKB_MOD_NAME_CAPS))
		return 1;
	return XKB_MOD_INVALID;
}

static uint32_t
xkb_state_serialize_layout(struct xkb_state *state, int type)
{
	(void)type;
	return state->group;
}

static void
wlr_seat_set_keyboard(struct wlr_seat *s, struct wlr_keyboard *kb)
{
	(void)s;
	(void)kb;
}

static void
wlr_seat_keyboard_notify_modifiers(struct wlr_seat *s, struct wlr_keyboard_modifiers *mods)
{
	(void)s;
	seat_depressed = mods->depressed;
	seat_latched = mods->latched;
}

static void
wlr_seat_keyboard_notify_key(struct wlr_seat *s, uint32_t time_msec, uint32_t key, uint32_t state)
{
	(void)s;
	(void)time_msec;
	(void)key;
	(void)state;
	if ((seat_depressed & ~1U) != 0 || seat_latched != 0)
		replay_bad_mods++;
	replay_key_events++;
}

#define wl_container_of(ptr, sample, member) ((struct as_kb_entry *)((char *)(ptr) - offsetof(struct as_kb_entry, member)))
#define wl_list_for_each(pos, head, member) for ((pos) = wl_container_of((head)->next, (pos), member); &(pos)->member != (head); (pos) = wl_container_of((pos)->member.next, (pos), member))

static void revertautoswitch(const Arg *arg);

#include "dwl_autoswitch.h"

static int fails;

static void
expect_int(const char *label, int got, int want)
{
	if (got != want) {
		fprintf(stderr, "FAIL: %s got=%d want=%d\n", label, got, want);
		fails++;
	}
}

static void
expect_size(const char *label, size_t got, size_t want)
{
	if (got != want) {
		fprintf(stderr, "FAIL: %s got=%zu want=%zu\n", label, got, want);
		fails++;
	}
}

static void
write_raw_file(const char *path, size_t nbytes, unsigned char byte_val)
{
	FILE *fp;
	unsigned char buf[4096];
	size_t chunk;
	size_t left;

	fp = fopen(path, "wb");
	if (!fp) {
		fprintf(stderr, "FAIL: fopen %s\n", path);
		fails++;
		return;
	}
	memset(buf, byte_val, sizeof(buf));
	left = nbytes;
	while (left > 0) {
		chunk = left < sizeof(buf) ? left : sizeof(buf);
		if (fwrite(buf, 1, chunk, fp) != chunk) {
			fprintf(stderr, "FAIL: fwrite %s\n", path);
			fails++;
			break;
		}
		left -= chunk;
	}
	fclose(fp);
}

static void
test_excl_oom_initial(void)
{
	struct autoswitch_state st;

	memset(&st, 0, sizeof(st));
	fail_realloc = 1;
	expect_int("oom initial add", autoswitch_excl_add(&st, 0x12345678U), 0);
	expect_size("oom initial len", st.excl_len, 0);
	expect_size("oom initial cap", st.excl_cap, 0);
	expect_int("oom initial has", autoswitch_excl_has(&st, 0x12345678U), 0);
	fail_realloc = 0;
	expect_int("recover initial add", autoswitch_excl_add(&st, 0x12345678U), 1);
	expect_size("recover initial len", st.excl_len, 1);
	expect_int("recover initial has", autoswitch_excl_has(&st, 0x12345678U), 1);
	autoswitch_free(&st);
}

static void
test_excl_oom_growth(void)
{
	struct autoswitch_state st;
	uint32_t i;

	memset(&st, 0, sizeof(st));
	fail_realloc = 0;
	for (i = 1; i <= 64; i++)
		expect_int("fill 64", autoswitch_excl_add(&st, i * 2654435761U), 1);
	expect_size("cap at 64", st.excl_cap, 64);
	fail_realloc = 1;
	expect_int("dup returns unchanged", autoswitch_excl_add(&st, 1U * 2654435761U), 0);
	expect_int("65th fails oom", autoswitch_excl_add(&st, 65U * 2654435761U), 0);
	expect_size("len stays 64", st.excl_len, 64);
	for (i = 1; i <= 64; i++)
		expect_int("preserved after oom", autoswitch_excl_has(&st, i * 2654435761U), 1);
	fail_realloc = 0;
	expect_int("65th recovers", autoswitch_excl_add(&st, 65U * 2654435761U), 1);
	expect_size("cap grows to 128", st.excl_cap, 128);
	autoswitch_free(&st);
}

static void
test_excl_roundtrip(const char *base)
{
	char xdg[256];
	char dir[320];
	char bin_path[384];
	char tmp_path[384];
	struct stat sb;

	snprintf(xdg, sizeof(xdg), "%s/nested/data", base);
	snprintf(dir, sizeof(dir), "%s/dwl-autoswitch", xdg);
	snprintf(bin_path, sizeof(bin_path), "%s/exclusions.bin", dir);
	snprintf(tmp_path, sizeof(tmp_path), "%s/exclusions.bin.tmp", dir);
	setenv("XDG_DATA_HOME", xdg, 1);

	autoswitch_free(&autoswitch);
	expect_int("add h1", autoswitch_excl_add(&autoswitch, 0x11111111U), 1);
	expect_int("add h2", autoswitch_excl_add(&autoswitch, 0x22222222U), 1);
	expect_int("add h3", autoswitch_excl_add(&autoswitch, 0x33333333U), 1);
	autoswitch_save_excl();
	expect_int("tmp removed", stat(tmp_path, &sb) != 0, 1);
	expect_int("bin exists", stat(bin_path, &sb) == 0, 1);

	autoswitch_free(&autoswitch);
	autoswitch_init_excl();
	expect_size("reload len", autoswitch.excl_len, 3);
	expect_int("reload h1", autoswitch_excl_has(&autoswitch, 0x11111111U), 1);
	expect_int("reload h2", autoswitch_excl_has(&autoswitch, 0x22222222U), 1);
	expect_int("reload h3", autoswitch_excl_has(&autoswitch, 0x33333333U), 1);
	autoswitch_free(&autoswitch);

	unlink(bin_path);
	rmdir(dir);
	rmdir(xdg);
	snprintf(xdg, sizeof(xdg), "%s/nested", base);
	rmdir(xdg);
}

static void
test_excl_corrupt_files(const char *base)
{
	char dir[320];
	char bin_path[384];

	setenv("XDG_DATA_HOME", base, 1);
	snprintf(dir, sizeof(dir), "%s/dwl-autoswitch", base);
	snprintf(bin_path, sizeof(bin_path), "%s/exclusions.bin", dir);

	autoswitch_free(&autoswitch);
	autoswitch_init_excl();
	expect_size("missing file len", autoswitch.excl_len, 0);

	mkdir(dir, 0700);
	write_raw_file(bin_path, 0, 0);
	autoswitch_init_excl();
	expect_size("empty file len", autoswitch.excl_len, 0);

	write_raw_file(bin_path, 5, 0xaa);
	autoswitch_init_excl();
	expect_size("misaligned file len", autoswitch.excl_len, 0);

	write_raw_file(bin_path, (1U << 20) + 4U, 0x55);
	autoswitch_init_excl();
	expect_size("oversized file len", autoswitch.excl_len, 0);

	autoswitch_free(&autoswitch);
	unlink(bin_path);
	rmdir(dir);
}

static void
send_key(KeyboardGroup *grp, uint32_t kc, uint32_t msec)
{
	struct wlr_keyboard_key_event ev;

	ev.time_msec = msec;
	ev.keycode = kc;
	ev.state = WL_KEYBOARD_KEY_STATE_PRESSED;
	autoswitch_handle_key(grp, &ev);
	ev.state = WL_KEYBOARD_KEY_STATE_RELEASED;
	autoswitch_handle_key(grp, &ev);
}

static void
test_dwl_hooks(const char *base)
{
	static const uint32_t privet[] = { KEY_G, KEY_H, KEY_B, KEY_D, KEY_T, KEY_N, KEY_SPACE };
	struct wlr_seat dummy_seat = { 0 };
	struct xkb_keymap keymap = { 0 };
	struct xkb_state xstate = { 0 };
	struct wlr_keyboard_group wgroup = { 0 };
	KeyboardGroup grp = { 0 };
	Arg arg = { 0 };
	struct wl_listener *destroy_l;
	char bin_path[384];
	size_t i;

	wl_list_init(&wgroup.keyboard.base.events.destroy.listener_list);
	wgroup.keyboard.keymap = &keymap;
	wgroup.keyboard.xkb_state = &xstate;
	wgroup.keyboard.repeat_info.delay = 250;
	grp.wlr_group = &wgroup;
	seat = &dummy_seat;
	kb_group = &grp;
	locked = 0;
	replay_key_events = 0;

	setenv("XDG_DATA_HOME", base, 1);
	autoswitch_free(&autoswitch);
	autoswitch_reset_all();
	autoswitch_add_kb(&wgroup.keyboard);

	for (i = 0; i < sizeof(privet) / sizeof(privet[0]); i++)
		send_key(&grp, privet[i], (uint32_t)(10 + i * 10));
	expect_int("hook flipped to ru", (int)xstate.group, AS_LAYOUT_RU);
	expect_int("hook replayed keys", replay_key_events > 0, 1);

	wgroup.keyboard.modifiers.depressed = WLR_MODIFIER_CTRL | WLR_MODIFIER_ALT;
	wgroup.keyboard.modifiers.latched = WLR_MODIFIER_LOGO;
	seat_depressed = wgroup.keyboard.modifiers.depressed;
	seat_latched = wgroup.keyboard.modifiers.latched;
	replay_bad_mods = 0;
	revertautoswitch(&arg);
	expect_int("revert restored us", (int)xstate.group, AS_LAYOUT_US);
	expect_size("revert saved excl", autoswitch.excl_len, 1);
	expect_int("replay cleared non-shift mods", replay_bad_mods, 0);
	expect_int("replay restored depressed mods", (int)seat_depressed, (int)(WLR_MODIFIER_CTRL | WLR_MODIFIER_ALT));
	expect_int("replay restored latched mods", (int)seat_latched, (int)WLR_MODIFIER_LOGO);
	wgroup.keyboard.modifiers.depressed = 0;
	wgroup.keyboard.modifiers.latched = 0;

	/* BackSpace held past repeat delay at time 0 with rollover to next key */
	autoswitch_reset_all();
	send_key(&grp, KEY_G, 0);
	send_key(&grp, KEY_H, 0);
	{
		struct wlr_keyboard_key_event ev;

		ev.time_msec = 0;
		ev.keycode = KEY_BACKSPACE;
		ev.state = WL_KEYBOARD_KEY_STATE_PRESSED;
		autoswitch_handle_key(&grp, &ev);
		ev.time_msec = 300;
		ev.keycode = KEY_B;
		ev.state = WL_KEYBOARD_KEY_STATE_PRESSED;
		autoswitch_handle_key(&grp, &ev);
		expect_size("bs repeat rollover reset buffer", autoswitch.len, 1);
		ev.time_msec = 310;
		ev.keycode = KEY_BACKSPACE;
		ev.state = WL_KEYBOARD_KEY_STATE_RELEASED;
		autoswitch_handle_key(&grp, &ev);
		expect_size("bs release after reset keeps new key", autoswitch.len, 1);
	}

	/* Null keymap, null xkb_state, and locked guards */
	wgroup.keyboard.keymap = NULL;
	send_key(&grp, KEY_A, 400);
	revertautoswitch(&arg);
	wgroup.keyboard.keymap = &keymap;
	wgroup.keyboard.xkb_state = NULL;
	send_key(&grp, KEY_A, 420);
	revertautoswitch(&arg);
	wgroup.keyboard.xkb_state = &xstate;
	locked = 1;
	revertautoswitch(&arg);
	locked = 0;

	destroy_l = (struct wl_listener *)wgroup.keyboard.base.events.destroy.listener_list.next;
	destroy_l->notify(destroy_l, NULL);
	autoswitch_free(&autoswitch);
	snprintf(bin_path, sizeof(bin_path), "%s/dwl-autoswitch/exclusions.bin", base);
	unlink(bin_path);
	snprintf(bin_path, sizeof(bin_path), "%s/dwl-autoswitch", base);
	rmdir(bin_path);
}

int
main(void)
{
	char tmpl[64];
	char *dir;

	strcpy(tmpl, "/tmp/dwl_as_test_XXXXXX");
	dir = mkdtemp(tmpl);
	if (!dir) {
		fprintf(stderr, "FAIL: mkdtemp\n");
		return 1;
	}
	test_excl_oom_initial();
	test_excl_oom_growth();
	test_excl_roundtrip(dir);
	test_excl_corrupt_files(dir);
	test_dwl_hooks(dir);
	rmdir(dir);
	if (fails) {
		fprintf(stderr, "FAIL: %d persistence failures\n", fails);
		return 1;
	}
	printf("PASS: persistence and oom tests\n");
	return 0;
}
