#ifndef MOCK_XKBCOMMON_H
#define MOCK_XKBCOMMON_H

#include <stdint.h>

typedef uint32_t xkb_mod_index_t;

enum {
	XKB_STATE_LAYOUT_EFFECTIVE = 1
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

void xkb_state_update_mask(struct xkb_state *state, uint32_t dep, uint32_t lat, uint32_t lck, uint32_t dg, uint32_t lg, uint32_t grp);
xkb_mod_index_t xkb_keymap_mod_get_index(struct xkb_keymap *keymap, const char *name);
uint32_t xkb_state_serialize_layout(struct xkb_state *state, int type);

#endif
