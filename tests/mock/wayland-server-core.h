#ifndef MOCK_WAYLAND_SERVER_CORE_H
#define MOCK_WAYLAND_SERVER_CORE_H

#include <stddef.h>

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

void wl_list_init(struct wl_list *list);
void wl_list_insert(struct wl_list *list, struct wl_list *elm);
void wl_list_remove(struct wl_list *elm);
void wl_signal_add(struct wl_signal *signal, struct wl_listener *listener);

#define wl_container_of(ptr, sample, member) \
    (__typeof__(sample))((char *)(ptr) - offsetof(__typeof__(*(sample)), member))

#define wl_list_for_each(pos, head, member) \
    for ((pos) = wl_container_of((head)->next, (pos), member); \
        &(pos)->member != (head); \
        (pos) = wl_container_of((pos)->member.next, (pos), member))

#endif
