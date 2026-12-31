#ifndef ARTCRAFT_RAD_DOCUMENT_H
#define ARTCRAFT_RAD_DOCUMENT_H

#include "form.h"

typedef enum {
    RAD_PROP_TITLE,
    RAD_PROP_NAME,
    RAD_PROP_CAPTION,
    RAD_PROP_X,
    RAD_PROP_Y,
    RAD_PROP_WIDTH,
    RAD_PROP_HEIGHT,
    RAD_PROP_KIND,
    RAD_PROP_ID,
    RAD_PROP_COUNT,
    RAD_PROP_BACKGROUND, RAD_PROP_ACCENT, RAD_PROP_BUTTON_COLOR, RAD_PROP_TEXT_COLOR
} RadProperty;

const char *rad_property_text(
    const RadForm *form,
    int selected,
    RadProperty property,
    char *number,
    size_t size
);

int rad_property_set(
    RadForm *form,
    int selected,
    RadProperty property,
    const char *value
);

int rad_component_delete(
    RadForm *form,
    size_t index
);

int rad_form_validate(const RadForm *form);

int rad_document_save(
    const RadForm *form,
    const char *filename
);

int rad_document_load(
    RadForm *form,
    const char *filename
);

#endif
