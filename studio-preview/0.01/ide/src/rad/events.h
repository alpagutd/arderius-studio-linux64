#ifndef IDE_RAD_EVENTS_H
#define IDE_RAD_EVENTS_H

#include <stddef.h>
#include <stdio.h>

typedef enum {
    RAD_EV_CREATE,
    RAD_EV_CLOSE,
    RAD_EV_CLICK,
    RAD_EV_CHANGE,
    RAD_EV_KEYDOWN,
    RAD_EV_KEYUP,
    RAD_EV_FOCUS,
    RAD_EV_BLUR,
    RAD_EV_RESIZE,
    RAD_EV_COUNT
} RadEventType;

typedef struct {
    unsigned component_id;
    RadEventType type;
    char *handler;
} RadEventBinding;

typedef struct {
    RadEventBinding *items;
    size_t count;
    size_t capacity;
} RadEvents;

const char *rad_event_name(RadEventType type);

int rad_event_identifier_valid(const char *name);

const char *rad_events_get(
    const RadEvents *,
    unsigned,
    RadEventType
);

int rad_events_set(
    RadEvents *,
    unsigned,
    RadEventType,
    const char *
);

void rad_events_remove_component(
    RadEvents *,
    unsigned
);

void rad_events_free(RadEvents *);

int rad_events_read_tail(FILE *, RadEvents *);
int rad_events_write_tail(FILE *, const RadEvents *);

#endif
