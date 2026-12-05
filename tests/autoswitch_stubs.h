enum {
	WL_KEYBOARD_KEY_STATE_RELEASED = 0,
	WL_KEYBOARD_KEY_STATE_PRESSED = 1,
	WLR_MODIFIER_SHIFT = 1U << 0,
	WLR_MODIFIER_CTRL = 1U << 2,
	WLR_MODIFIER_ALT = 1U << 3,
	WLR_MODIFIER_LOGO = 1U << 6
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

typedef struct KeyboardGroup KeyboardGroup;

struct KeyboardGroup {
	struct wlr_keyboard_group *wlr_group;
	uint32_t mods;
};

typedef struct Arg Arg;

struct Arg {
	int i;
};

extern struct wlr_seat *seat;
extern KeyboardGroup *kb_group;
extern int locked;

void wlr_seat_set_keyboard(struct wlr_seat *s, struct wlr_keyboard *kb);
void wlr_seat_keyboard_notify_modifiers(struct wlr_seat *s, struct wlr_keyboard_modifiers *mods);
void wlr_seat_keyboard_notify_key(struct wlr_seat *s, uint32_t time_msec, uint32_t key, uint32_t state);
void revertautoswitch(const Arg *arg);
