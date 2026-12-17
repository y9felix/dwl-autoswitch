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
#include <wayland-server-core.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_seat.h>
#include <xkbcommon/xkbcommon.h>

#include "alloc_stub.h"
#include "autoswitch.h"
#include "dwl_autoswitch.h"

static int replay_key_events;
static int replay_bs_events;
static uint32_t seat_depressed;
static uint32_t seat_latched;
static int replay_bad_mods;
static int fails;

void
wl_list_init(struct wl_list *list)
{
	list->prev = list;
	list->next = list;
}

void
wl_list_insert(struct wl_list *list, struct wl_list *elm)
{
	elm->prev = list;
	elm->next = list->next;
	list->next = elm;
	elm->next->prev = elm;
}

void
wl_list_remove(struct wl_list *elm)
{
	elm->prev->next = elm->next;
	elm->next->prev = elm->prev;
	elm->next = NULL;
	elm->prev = NULL;
}

void
wl_signal_add(struct wl_signal *signal, struct wl_listener *listener)
{
	wl_list_insert(signal->listener_list.prev, &listener->link);
}

void
xkb_state_update_mask(struct xkb_state *state, uint32_t dep, uint32_t lat, uint32_t lck, uint32_t dg, uint32_t lg, uint32_t grp)
{
	(void)dep;
	(void)lat;
	(void)lck;
	(void)dg;
	(void)lg;
	state->group = grp;
}

xkb_mod_index_t
xkb_keymap_mod_get_index(struct xkb_keymap *keymap, const char *name)
{
	(void)keymap;
	if (strcmp(name, XKB_MOD_NAME_SHIFT) == 0)
		return 0;
	if (strcmp(name, XKB_MOD_NAME_CAPS) == 0)
		return 1;
	return XKB_MOD_INVALID;
}

uint32_t
xkb_state_serialize_layout(struct xkb_state *state, int type)
{
	(void)type;
	return state->group;
}

void
wlr_seat_set_keyboard(struct wlr_seat *s, struct wlr_keyboard *kb)
{
	(void)s;
	(void)kb;
}

void
wlr_seat_keyboard_notify_modifiers(struct wlr_seat *s, struct wlr_keyboard_modifiers *mods)
{
	(void)s;
	seat_depressed = mods->depressed;
	seat_latched = mods->latched;
}

void
wlr_seat_keyboard_notify_key(struct wlr_seat *s, uint32_t time_msec, uint32_t key, uint32_t state)
{
	(void)s;
	(void)time_msec;
	if ((seat_depressed & ~1U) != 0 || seat_latched != 0)
		replay_bad_mods++;
	if (state == WL_KEYBOARD_KEY_STATE_PRESSED && key == KEY_BACKSPACE)
		replay_bs_events++;
	replay_key_events++;
}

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

	if (!(fp = fopen(path, "wb"))) {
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
init_kb(struct wlr_keyboard *kb, struct xkb_keymap *keymap, struct xkb_state *xstate)
{
	memset(kb, 0, sizeof(*kb));
	memset(keymap, 0, sizeof(*keymap));
	memset(xstate, 0, sizeof(*xstate));
	wl_list_init(&kb->base.events.destroy.listener_list);
	kb->keymap = keymap;
	kb->xkb_state = xstate;
	kb->repeat_info.delay = 250;
}

static void
send_key(struct wlr_seat *seat, struct wlr_keyboard *kb, uint32_t mods, uint32_t kc, uint32_t msec)
{
	struct wlr_keyboard_key_event ev;

	ev.time_msec = msec;
	ev.keycode = kc;
	ev.state = WL_KEYBOARD_KEY_STATE_PRESSED;
	dwl_autoswitch_handle_key(seat, kb, mods, &ev);
	ev.state = WL_KEYBOARD_KEY_STATE_RELEASED;
	dwl_autoswitch_handle_key(seat, kb, mods, &ev);
}

static void
send_seq(struct wlr_seat *seat, struct wlr_keyboard *kb, const uint32_t *keys, size_t n, uint32_t start_ms)
{
	size_t i;

	for (i = 0; i < n; i++)
		send_key(seat, kb, 0, keys[i], (uint32_t)(start_ms + i * 10));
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
	static const uint32_t privet[] = { KEY_G, KEY_H, KEY_B, KEY_D, KEY_T, KEY_N, KEY_SPACE };
	struct wlr_seat seat = { 0 };
	struct xkb_keymap keymap;
	struct xkb_state xstate;
	struct wlr_keyboard kb;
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

	init_kb(&kb, &keymap, &xstate);
	dwl_autoswitch_free();
	dwl_autoswitch_reset();
	dwl_autoswitch_add_kb(&kb);
	send_seq(&seat, &kb, privet, sizeof(privet) / sizeof(privet[0]), 10);
	expect_int("roundtrip flipped", (int)xstate.group, AS_LAYOUT_RU);
	dwl_autoswitch_revert(&seat, &kb);
	expect_int("roundtrip reverted", (int)xstate.group, AS_LAYOUT_US);
	expect_int("tmp removed", stat(tmp_path, &sb) != 0, 1);
	expect_int("bin exists", stat(bin_path, &sb) == 0, 1);

	dwl_autoswitch_free();
	dwl_autoswitch_reset();
	dwl_autoswitch_init();
	dwl_autoswitch_add_kb(&kb);
	xstate.group = AS_LAYOUT_US;
	send_seq(&seat, &kb, privet, sizeof(privet) / sizeof(privet[0]), 200);
	expect_int("reloaded excl blocks reflip", (int)xstate.group, AS_LAYOUT_US);
	dwl_autoswitch_free();

	unlink(bin_path);
	rmdir(dir);
	rmdir(xdg);
	snprintf(xdg, sizeof(xdg), "%s/nested", base);
	rmdir(xdg);
}

static void
check_corrupt_case(const char *label, const char *bin_path, size_t nbytes, unsigned char val)
{
	static const uint32_t privet[] = { KEY_G, KEY_H, KEY_B, KEY_D, KEY_T, KEY_N, KEY_SPACE };
	struct wlr_seat seat = { 0 };
	struct xkb_keymap keymap;
	struct xkb_state xstate;
	struct wlr_keyboard kb;

	if (nbytes != (size_t)-1)
		write_raw_file(bin_path, nbytes, val);
	init_kb(&kb, &keymap, &xstate);
	dwl_autoswitch_free();
	dwl_autoswitch_reset();
	dwl_autoswitch_init();
	dwl_autoswitch_add_kb(&kb);
	send_seq(&seat, &kb, privet, sizeof(privet) / sizeof(privet[0]), 10);
	expect_int(label, (int)xstate.group, AS_LAYOUT_RU);
	dwl_autoswitch_free();
}

static void
test_excl_corrupt_files(const char *base)
{
	char dir[320];
	char bin_path[384];

	setenv("XDG_DATA_HOME", base, 1);
	snprintf(dir, sizeof(dir), "%s/dwl-autoswitch", base);
	snprintf(bin_path, sizeof(bin_path), "%s/exclusions.bin", dir);

	check_corrupt_case("missing file allows flip", bin_path, (size_t)-1, 0);
	mkdir(dir, 0700);
	check_corrupt_case("empty file allows flip", bin_path, 0, 0);
	check_corrupt_case("misaligned file allows flip", bin_path, 5, 0xaa);
	check_corrupt_case("oversized file allows flip", bin_path, (1U << 20) + 4U, 0x55);

	unlink(bin_path);
	rmdir(dir);
}

static void
test_bs_repeat_and_guards(struct wlr_seat *seat, struct wlr_keyboard *kb, struct xkb_keymap *keymap, struct xkb_state *xstate)
{
	static const uint32_t rest[] = { KEY_LEFTBRACE, KEY_J, KEY_X, KEY_E, KEY_SPACE };
	struct wlr_keyboard_key_event ev;

	dwl_autoswitch_reset();
	replay_bs_events = 0;
	xstate->group = AS_LAYOUT_US;
	send_key(seat, kb, 0, KEY_G, 0);
	send_key(seat, kb, 0, KEY_H, 0);
	ev.time_msec = 0;
	ev.keycode = KEY_BACKSPACE;
	ev.state = WL_KEYBOARD_KEY_STATE_PRESSED;
	dwl_autoswitch_handle_key(seat, kb, 0, &ev);
	ev.time_msec = 300;
	ev.keycode = KEY_Z;
	ev.state = WL_KEYBOARD_KEY_STATE_PRESSED;
	dwl_autoswitch_handle_key(seat, kb, 0, &ev);
	ev.time_msec = 305;
	ev.state = WL_KEYBOARD_KEY_STATE_RELEASED;
	dwl_autoswitch_handle_key(seat, kb, 0, &ev);
	ev.time_msec = 310;
	ev.keycode = KEY_BACKSPACE;
	ev.state = WL_KEYBOARD_KEY_STATE_RELEASED;
	dwl_autoswitch_handle_key(seat, kb, 0, &ev);
	send_seq(seat, kb, rest, sizeof(rest) / sizeof(rest[0]), 320);
	expect_int("bs repeat rollover reset then flipped", (int)xstate->group, AS_LAYOUT_RU);
	expect_int("bs repeat rollover replayed 5 bs", replay_bs_events, 5);

	kb->keymap = NULL;
	send_key(seat, kb, 0, KEY_A, 400);
	dwl_autoswitch_revert(seat, kb);
	kb->keymap = keymap;
	kb->xkb_state = NULL;
	send_key(seat, kb, 0, KEY_A, 420);
	dwl_autoswitch_revert(seat, kb);
	kb->xkb_state = xstate;
}

static void
test_char_repeat_guard(struct wlr_seat *seat, struct wlr_keyboard *kb, struct xkb_state *xstate)
{
	static const uint32_t prefix[] = { KEY_G, KEY_H, KEY_B, KEY_D };
	struct wlr_keyboard_key_event ev;

	dwl_autoswitch_reset();
	xstate->group = AS_LAYOUT_US;
	send_seq(seat, kb, prefix, sizeof(prefix) / sizeof(prefix[0]), 0);
	ev.time_msec = 50;
	ev.keycode = KEY_T;
	ev.state = WL_KEYBOARD_KEY_STATE_PRESSED;
	dwl_autoswitch_handle_key(seat, kb, 0, &ev);
	ev.time_msec = 350;
	ev.state = WL_KEYBOARD_KEY_STATE_RELEASED;
	dwl_autoswitch_handle_key(seat, kb, 0, &ev);
	send_key(seat, kb, 0, KEY_N, 360);
	send_key(seat, kb, 0, KEY_SPACE, 370);
	expect_int("held char release resets buffer", (int)xstate->group, AS_LAYOUT_US);

	dwl_autoswitch_reset();
	xstate->group = AS_LAYOUT_US;
	send_seq(seat, kb, prefix, sizeof(prefix) / sizeof(prefix[0]), 0);
	ev.time_msec = 50;
	ev.keycode = KEY_T;
	ev.state = WL_KEYBOARD_KEY_STATE_PRESSED;
	dwl_autoswitch_handle_key(seat, kb, 0, &ev);
	ev.time_msec = 350;
	ev.keycode = KEY_N;
	ev.state = WL_KEYBOARD_KEY_STATE_PRESSED;
	dwl_autoswitch_handle_key(seat, kb, 0, &ev);
	ev.time_msec = 360;
	ev.state = WL_KEYBOARD_KEY_STATE_RELEASED;
	dwl_autoswitch_handle_key(seat, kb, 0, &ev);
	ev.time_msec = 370;
	ev.keycode = KEY_T;
	ev.state = WL_KEYBOARD_KEY_STATE_RELEASED;
	dwl_autoswitch_handle_key(seat, kb, 0, &ev);
	send_key(seat, kb, 0, KEY_SPACE, 380);
	expect_int("held char rollover resets buffer", (int)xstate->group, AS_LAYOUT_US);
}

static void
test_dwl_hooks(const char *base)
{
	static const uint32_t privet[] = { KEY_G, KEY_H, KEY_B, KEY_D, KEY_T, KEY_N, KEY_SPACE };
	struct wlr_seat dummy_seat = { 0 };
	struct xkb_keymap keymap;
	struct xkb_state xstate;
	struct wlr_keyboard kb;
	char bin_path[384];

	setenv("XDG_DATA_HOME", base, 1);
	init_kb(&kb, &keymap, &xstate);
	replay_key_events = 0;

	dwl_autoswitch_free();
	dwl_autoswitch_reset();
	dwl_autoswitch_add_kb(&kb);

	send_seq(&dummy_seat, &kb, privet, sizeof(privet) / sizeof(privet[0]), 10);
	expect_int("hook flipped to ru", (int)xstate.group, AS_LAYOUT_RU);
	expect_int("hook replayed keys", replay_key_events > 0, 1);

	kb.modifiers.depressed = WLR_MODIFIER_CTRL | WLR_MODIFIER_ALT;
	kb.modifiers.latched = WLR_MODIFIER_LOGO;
	seat_depressed = kb.modifiers.depressed;
	seat_latched = kb.modifiers.latched;
	replay_bad_mods = 0;
	dwl_autoswitch_revert(&dummy_seat, &kb);
	expect_int("revert restored us", (int)xstate.group, AS_LAYOUT_US);
	expect_int("replay cleared non-shift mods", replay_bad_mods, 0);
	expect_int("replay restored depressed mods", (int)seat_depressed, (int)(WLR_MODIFIER_CTRL | WLR_MODIFIER_ALT));
	expect_int("replay restored latched mods", (int)seat_latched, (int)WLR_MODIFIER_LOGO);
	kb.modifiers.depressed = 0;
	kb.modifiers.latched = 0;
	send_seq(&dummy_seat, &kb, privet, sizeof(privet) / sizeof(privet[0]), 100);
	expect_int("revert saved excl", (int)xstate.group, AS_LAYOUT_US);

	test_bs_repeat_and_guards(&dummy_seat, &kb, &keymap, &xstate);
	test_char_repeat_guard(&dummy_seat, &kb, &xstate);

	dwl_autoswitch_free();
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
	if (!(dir = mkdtemp(tmpl))) {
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
