#ifndef IDE_COMPONENT_H
#define IDE_COMPONENT_H

#include "../editor.h"

enum {
    COMPONENT_BUTTON = 0,
    COMPONENT_LABEL,
    COMPONENT_EDIT,
    COMPONENT_CHECKBOX,
    COMPONENT_RADIOBUTTON,
    COMPONENT_LISTBOX,
    COMPONENT_COMBOBOX,
    COMPONENT_PANEL,
    COMPONENT_MEMO,
    COMPONENT_COUNT
};

const char *component_name(int id);
int component_insert(EditorBuffer *editor, int id);

#endif
