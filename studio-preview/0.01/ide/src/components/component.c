#include "component.h"
#include <stdio.h>

static unsigned counters[COMPONENT_COUNT];

const char *component_name(int id)
{
    static const char *names[COMPONENT_COUNT] = {
        "Button", "Label", "Edit", "CheckBox", "RadioButton",
        "ListBox", "ComboBox", "Panel", "Memo"
    };

    if (id < 0 || id >= COMPONENT_COUNT)
        return "Unknown";

    return names[id];
}

int component_insert(EditorBuffer *editor, int id)
{
    char code[512];
    unsigned number;

    if (!editor || id < 0 || id >= COMPONENT_COUNT)
        return 0;

    number = ++counters[id];

    switch (id) {
    case COMPONENT_BUTTON:
        snprintf(code, sizeof(code),
            "Button%u := TButton.Create(Self);\n"
            "Button%u.Caption := 'Button%u';\n"
            "Button%u.Parent := Form1;\n\n",
            number, number, number, number);
        break;

    case COMPONENT_LABEL:
        snprintf(code, sizeof(code),
            "Label%u := TLabel.Create(Self);\n"
            "Label%u.Caption := 'Label%u';\n"
            "Label%u.Parent := Form1;\n\n",
            number, number, number, number);
        break;

    case COMPONENT_EDIT:
        snprintf(code, sizeof(code),
            "Edit%u := TEdit.Create(Self);\n"
            "Edit%u.Parent := Form1;\n\n",
            number, number);
        break;

    case COMPONENT_CHECKBOX:
        snprintf(code, sizeof(code),
            "CheckBox%u := TCheckBox.Create(Self);\n"
            "CheckBox%u.Caption := 'CheckBox%u';\n"
            "CheckBox%u.Parent := Form1;\n\n",
            number, number, number, number);
        break;

    case COMPONENT_RADIOBUTTON:
        snprintf(code, sizeof(code),
            "RadioButton%u := TRadioButton.Create(Self);\n"
            "RadioButton%u.Caption := 'RadioButton%u';\n"
            "RadioButton%u.Parent := Form1;\n\n",
            number, number, number, number);
        break;

    case COMPONENT_LISTBOX:
        snprintf(code, sizeof(code),
            "ListBox%u := TListBox.Create(Self);\n"
            "ListBox%u.Parent := Form1;\n\n",
            number, number);
        break;

    case COMPONENT_COMBOBOX:
        snprintf(code, sizeof(code),
            "ComboBox%u := TComboBox.Create(Self);\n"
            "ComboBox%u.Parent := Form1;\n\n",
            number, number);
        break;

    case COMPONENT_PANEL:
        snprintf(code, sizeof(code),
            "Panel%u := TPanel.Create(Self);\n"
            "Panel%u.Parent := Form1;\n\n",
            number, number);
        break;

    case COMPONENT_MEMO:
        snprintf(code, sizeof(code),
            "Memo%u := TMemo.Create(Self);\n"
            "Memo%u.Parent := Form1;\n\n",
            number, number);
        break;

    default:
        return 0;
    }

    return editor_insert_text(editor, code);
}
