#ifndef ARTCRAFT_RAD_FORM_H
#define ARTCRAFT_RAD_FORM_H

#include <stddef.h>
#include <stdio.h>
#include "events.h"

typedef enum {
    RAD_BUTTON = 0,
    RAD_LABEL,
    RAD_EDIT,
    RAD_CHECKBOX,
    RAD_RADIOBUTTON,
    RAD_LISTBOX,
    RAD_COMBOBOX,
    RAD_PANEL,
    RAD_MEMO,
    RAD_KIND_COUNT
} RadKind;

typedef enum {
    RAD_PASCAL = 0,
    RAD_C,
    RAD_LUA
} RadLanguage;

enum {
    RAD_OK = 0,
    RAD_ERROR = -1,
    RAD_EXISTS = -2
};

typedef struct {
    RadKind kind;

    unsigned id;

    int x;
    int y;
    int width;
    int height;

    char *name;
    char *caption;
} RadComponent;

typedef struct {
    char *title;

    int width;
    int height;

    RadComponent *components;

    size_t count;
    size_t capacity;
    RadEvents events;
    unsigned background, accent, button, text;
} RadForm;

int rad_form_init(RadForm *form);
void rad_form_default_style(RadForm *form);

void rad_form_free(RadForm *form);

int rad_form_add(
    RadForm *form,
    RadKind kind
);

int rad_form_hit(
    const RadForm *form,
    int x,
    int y
);

int rad_form_move(
    RadForm *form,
    size_t index,
    int x,
    int y
);

const char *rad_kind_name(RadKind kind);

/* ID 0 denotes the form; nonzero IDs must belong to a component. */
int rad_form_event_supported(const RadForm *, unsigned id, RadEventType);
int rad_form_event_set(RadForm *, unsigned id, RadEventType, const char *);
int rad_form_events_valid(const RadForm *);


int rad_generate(
    const RadForm *form,
    RadLanguage language,
    const char *library_root,
    FILE *output
);

int rad_export_new(
    const RadForm *form,
    RadLanguage language,
    const char *library_root,
    const char *filename
);

/* Native C/Pascal templates use the shared Linux64 runtime. Lua retains its portable generator. */
int rad_export_native(const RadForm *,RadLanguage,const char *,const char *);
#endif
