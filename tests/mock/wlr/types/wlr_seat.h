#ifndef MOCK_WLR_SEAT_H
#define MOCK_WLR_SEAT_H

#include <stdint.h>
#include <wlr/types/wlr_keyboard.h>

struct wlr_seat {
	int dummy;
};

void wlr_seat_set_keyboard(struct wlr_seat *s, struct wlr_keyboard *kb);
void wlr_seat_keyboard_notify_modifiers(struct wlr_seat *s, struct wlr_keyboard_modifiers *mods);
void wlr_seat_keyboard_notify_key(struct wlr_seat *s, uint32_t time_msec, uint32_t key, uint32_t state);

#endif
