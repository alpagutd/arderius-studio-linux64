#include "form.h"

#include <stdint.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static const char *const kind_names[] = {
    "Button",
    "Label",
    "Edit",
    "CheckBox",
    "RadioButton",
    "ListBox",
    "ComboBox",
    "Panel",
    "Memo"
};

static const char *const kind_files[] = {
    "button",
    "label",
    "edit",
    "checkbox",
    "radiobutton",
    "listbox",
    "combobox",
    "panel",
    "memo"
};

static const char *const language_paths[] = {
    "pascal",
    "c",
    "lua"
};

static char *copy_string(const char *s)
{
    size_t n = strlen(s) + 1;

    char *result = malloc(n);

    if (result)
        memcpy(result, s, n);

    return result;
}

const char *rad_kind_name(RadKind kind)
{
    if ((unsigned)kind >= RAD_KIND_COUNT)
        return "Unknown";

    return kind_names[kind];
}

void rad_form_default_style(RadForm *form)
{
    form->background=0xFFFFFF;
    form->accent=0x3879B9;
    form->button=0xE8E8E8;
    form->text=0x202020;
}

int rad_form_init(RadForm *form)
{
    if (!form)
        return 0;

    memset(form, 0, sizeof(*form));

    form->title = copy_string("Form1");

    if (!form->title)
        return 0;

    form->width = 320;
    form->height = 240;
    rad_form_default_style(form);

    return 1;
}

void rad_form_free(RadForm *form)
{
    if (!form)
        return;

    for (size_t i = 0; i < form->count; ++i) {
        free(form->components[i].name);
        free(form->components[i].caption);
    }

    free(form->components);
    free(form->title);
    rad_events_free(&form->events);

    memset(form, 0, sizeof(*form));
}

static int reserve_components(RadForm *form)
{
    RadComponent *next;
    size_t capacity;

    if (form->count < form->capacity)
        return 1;

    if (form->capacity > SIZE_MAX / 2)
        return 0;

    capacity = form->capacity ?
        form->capacity * 2 : 8;

    if (capacity > SIZE_MAX / sizeof(RadComponent))
        return 0;

    next = realloc(
        form->components,
        capacity * sizeof(RadComponent)
    );

    if (!next)
        return 0;

    form->components = next;
    form->capacity = capacity;

    return 1;
}

static int name_in_use(
    const RadForm *form,
    const char *name
)
{
    for (size_t i = 0; i < form->count; ++i) {

        const char *a = form->components[i].name;
        const char *b = name;

        while (*a && *b &&
               tolower((unsigned char)*a) ==
               tolower((unsigned char)*b)) {
            ++a;
            ++b;
        }

        if (*a == 0 && *b == 0)
            return 1;
    }

    return 0;
}

int rad_form_add(RadForm *form, RadKind kind)
{
    RadComponent component;
    char name[64];

    if (!form || !form->title ||
        (unsigned)kind >= RAD_KIND_COUNT)
        return 0;

    /*
     * Native KolibriOS button identifiers
     * occupy 24 bits. ID 65535 is reserved.
     */
    if (form->count >= 0xFFFF00U)
        return 0;

    if (!reserve_components(form))
        return 0;

    memset(&component, 0, sizeof(component));

    component.kind = kind;
    component.id = 100U;

    for (size_t i = 0; i < form->count; ++i) {

        if (form->components[i].id >= component.id)
            component.id = form->components[i].id + 1;
    }

    if (component.id == 65535U)
        ++component.id;

    if (component.id > 0xFFFFFFU)
        return 0;

    component.width = 110;
    component.height = 24;

    if (kind == RAD_MEMO ||
        kind == RAD_LISTBOX ||
        kind == RAD_PANEL)
        component.height = 64;

    component.x = 10 + (int)(form->count % 2) * 125;

    component.y =
        10 + (int)((form->count / 2) % 3) * 72;

    unsigned long serial =
        (unsigned long)form->count + 1;

    do {
        snprintf(
            name,
            sizeof(name),
            "%s%lu",
            rad_kind_name(kind),
            serial++
        );
    } while (name_in_use(form, name));

    if (component.width > form->width)
        component.width = form->width;

    if (component.height > form->height)
        component.height = form->height;

    if (component.x + component.width > form->width)
        component.x = form->width - component.width;

    if (component.y + component.height > form->height)
        component.y = form->height - component.height;

    component.name = copy_string(name);
    component.caption = copy_string(name);

    if (!component.name || !component.caption) {

        free(component.name);
        free(component.caption);

        return 0;
    }

    form->components[form->count++] = component;

    return 1;
}

int rad_form_hit(
    const RadForm *form,
    int x,
    int y
)
{
    if (!form)
        return -1;

    for (size_t n = form->count; n > 0; --n) {

        const RadComponent *c =
            &form->components[n - 1];

        if (x >= c->x &&
            x < c->x + c->width &&
            y >= c->y &&
            y < c->y + c->height)
            return (int)(n - 1);
    }

    return -1;
}

int rad_form_move(
    RadForm *form,
    size_t index,
    int x,
    int y
)
{
    RadComponent *c;

    if (!form || index >= form->count)
        return 0;

    c = &form->components[index];

    if (x + c->width > form->width)
        x = form->width - c->width;

    if (y + c->height > form->height)
        y = form->height - c->height;

    if (x < 0)
        x = 0;

    if (y < 0)
        y = 0;

    if (c->x == x && c->y == y)
        return 0;

    c->x = x;
    c->y = y;

    return 1;
}

int rad_form_event_supported(const RadForm *form, unsigned id, RadEventType type)
{
    if (!form || !form->title)
        return 0;
    if (!id)
        return type == RAD_EV_CREATE || type == RAD_EV_CLOSE ||
               type == RAD_EV_CLICK || type == RAD_EV_KEYDOWN;
    for (size_t i = 0; i < form->count; ++i) {
        if (form->components[i].id == id) {
            RadKind kind=form->components[i].kind;
            return type == RAD_EV_CLICK || type == RAD_EV_KEYDOWN ||
                   type == RAD_EV_FOCUS || type == RAD_EV_BLUR ||
                   (type==RAD_EV_CHANGE&&(kind==RAD_EDIT||kind==RAD_MEMO||kind==RAD_CHECKBOX||kind==RAD_RADIOBUTTON||kind==RAD_LISTBOX||kind==RAD_COMBOBOX));
        }
    }
    return 0;
}

int rad_form_event_set(RadForm *form, unsigned id, RadEventType type, const char *name)
{
    return rad_form_event_supported(form, id, type) &&
           rad_events_set(&form->events, id, type, name);
}

int rad_form_events_valid(const RadForm *form)
{
    if (!form) return 0;
    for (size_t i = 0; i < form->events.count; ++i) {
        const RadEventBinding *b = &form->events.items[i];
        if (!rad_form_event_supported(form, b->component_id, b->type) ||
            !rad_event_identifier_valid(b->handler))
            return 0;
    }
    return 1;
}

/* =========================================================
 * LANGUAGE-SPECIFIC STRING ESCAPING
 * ========================================================= */

static int write_literal(
    FILE *out,
    RadLanguage language,
    const char *value
)
{
    if (language == RAD_PASCAL) {

        if (fputc(39, out) == EOF)
            return 0;

        for (const unsigned char *p =
                (const unsigned char *)value;
             *p;
             ++p) {

            if (*p == 39) {
                if (fputs("''", out) == EOF)
                    return 0;
            }
            else if (*p < 32) {
                if (fprintf(out, "'#%u'", *p) < 0)
                    return 0;
            }
            else if (fputc(*p, out) == EOF)
                return 0;
        }

        return fputc(39, out) != EOF;
    }

    if (fputc('"', out) == EOF)
        return 0;

    for (const unsigned char *p =
            (const unsigned char *)value;
         *p;
         ++p) {

        if (*p == '"' || *p == '\\') {

            if (fputc('\\', out) == EOF ||
                fputc(*p, out) == EOF)
                return 0;
        }
        else if (*p < 32) {

            if (language == RAD_C) {
                if (fprintf(out, "\\%03o", *p) < 0)
                    return 0;
            }
            else {
                if (fprintf(out, "\\%03u", *p) < 0)
                    return 0;
            }
        }
        else if (fputc(*p, out) == EOF)
            return 0;
    }

    return fputc('"', out) != EOF;
}

/* =========================================================
 * TEMPLATE EXPANSION
 * ========================================================= */

static int same_handler(const char *a, const char *b)
{
    while (*a && *b && tolower((unsigned char)*a) == tolower((unsigned char)*b)) {
        ++a; ++b;
    }
    return !*a && !*b;
}

static const char *canonical_handler(const RadForm *form, size_t index)
{
    const char *name = form->events.items[index].handler;
    for (size_t i = 0; i < index; ++i)
        if (same_handler(form->events.items[i].handler, name))
            return form->events.items[i].handler;
    return name;
}

static int render_template(
    const char *root, RadLanguage language, const char *folder,
    const char *name, const RadForm *form, const RadComponent *component,
    const char *handler, FILE *output);

static int emit_handlers(FILE *out, const char *root, RadLanguage lang,
                         const RadForm *form)
{
    for (size_t i = 0; i < form->events.count; ++i) {
        const char *name = form->events.items[i].handler;
        if (canonical_handler(form, i) != name)
            continue;
        if (!render_template(root, lang, "events", "handler", form, NULL, name, out))
            return 0;
    }
    return 1;
}

static int emit_dispatch(FILE *out, RadLanguage lang, const RadForm *form)
{
    for (size_t i = 0; i < form->events.count; ++i) {
        const RadEventBinding *b = &form->events.items[i];
        const char *name = canonical_handler(form, i);
        int result;
        if (lang == RAD_PASCAL)
            result = fprintf(out, "  if (Sender = %u) and (EventType = %d) then\n"
                             "  begin\n    rad_user_%s(Sender, Value);\n    Exit;\n  end;\n",
                             b->component_id, (int)b->type, name);
        else if (lang == RAD_C)
            result = fprintf(out, "    if (sender == %u && event_type == %d) {\n"
                             "        rad_user_%s(sender, value);\n        return;\n    }\n",
                             b->component_id, (int)b->type, name);
        else
            result = fprintf(out, "  if sender == %u and event_type == %d then\n"
                             "    rad_user_%s(sender, value)\n    return true\n  end\n",
                             b->component_id, (int)b->type, name);
        if (result < 0) return 0;
    }
    return 1;
}

static int emit_token(
    FILE *output,
    RadLanguage language,
    const RadForm *form,
    const RadComponent *c,
    const char *token,
    const char *root,
    const char *handler
)
{
    if (!strcmp(token, "EVENT_HANDLERS"))
        return !handler && emit_handlers(output, root, language, form);
    if (!strcmp(token, "EVENT_DISPATCH"))
        return !handler && emit_dispatch(output, language, form);
    if (!strcmp(token, "HANDLER"))
        return handler && fprintf(output, "rad_user_%s", handler) >= 0;
    if (!strcmp(token, "BG") || !strcmp(token, "ACCENT") ||
        !strcmp(token, "BUTTON") || !strcmp(token, "TEXT")) {
        unsigned color = !strcmp(token,"BG") ? form->background :
            !strcmp(token,"ACCENT") ? form->accent :
            !strcmp(token,"BUTTON") ? form->button : form->text;
        return fprintf(output, language == RAD_PASCAL ? "$%06X" : "0x%06X",
                       color & 0xFFFFFFU) >= 0;
    }
    if (!strcmp(token, "TITLE"))
        return write_literal(
            output, language, form->title
        );

    if (!strcmp(token, "WIDTH"))
        return fprintf(output, "%d", form->width) >= 0;

    if (!strcmp(token, "HEIGHT"))
        return fprintf(output, "%d", form->height) >= 0;

    if (!strcmp(token, "COUNT"))
        return fprintf(
            output, "%lu",
            (unsigned long)form->count
        ) >= 0;

    if (!c)
        return 0;

    if (!strcmp(token, "NAME"))
        return write_literal(
            output, language, c->name
        );

    if (!strcmp(token, "CAPTION"))
        return write_literal(
            output, language, c->caption
        );

    if (!strcmp(token, "ID"))
        return fprintf(output, "%u", c->id) >= 0;

    if (!strcmp(token, "X"))
        return fprintf(output, "%d", c->x) >= 0;

    if (!strcmp(token, "Y"))
        return fprintf(output, "%d", c->y) >= 0;

    if (!strcmp(token, "W"))
        return fprintf(output, "%d", c->width) >= 0;

    if (!strcmp(token, "H"))
        return fprintf(output, "%d", c->height) >= 0;

    return 0;
}

static int render_template(
    const char *root,
    RadLanguage language,
    const char *folder,
    const char *name,
    const RadForm *form,
    const RadComponent *component,
    const char *handler,
    FILE *output
)
{
    char path[512];

    int n = snprintf(
        path,
        sizeof(path),
        "%s/%s/%s/%s.tpl",
        root,
        language_paths[language],
        folder,
        name
    );

    if (n < 0 || (size_t)n >= sizeof(path))
        return 0;

    FILE *input = fopen(path, "rb");

    if (!input)
        return 0;

    int ch;
    int success = 1;

    /*
     * Only one template file is open at a time.
     * No complete language library is loaded.
     */
    while ((ch = fgetc(input)) != EOF) {

        if (ch != '@') {

            if (fputc(ch, output) == EOF) {
                success = 0;
                break;
            }

            continue;
        }

        char token[32];
        size_t used = 0;

        while ((ch = fgetc(input)) != EOF &&
               ch != '@') {

            if (used + 1 >= sizeof(token)) {
                success = 0;
                break;
            }

            token[used++] = (char)ch;
        }

        if (!success || ch != '@') {
            success = 0;
            break;
        }

        token[used] = '\0';

        if (used == 0) {
            if (fputc('@', output) == EOF) {
                success = 0;
                break;
            }
        }
        else if (!emit_token(
                     output,
                     language,
                     form,
                     component,
                     token,
                     root,
                     handler
                 )) {

            success = 0;
            break;
        }
    }

    if (ferror(input) || ferror(output))
        success = 0;

    fclose(input);

    return success;
}

static int rad_generate_target(
    const RadForm *form,
    RadLanguage language,
    const char *library_root,
    FILE *output, int native
)
{
    if (!form || !form->title ||
        !library_root || !output ||
        (unsigned)language > RAD_LUA || !rad_form_events_valid(form))
        return 0;

    /* Free Pascal 2.4.4 limits identifiers to 127 bytes; prefix is 9. */
    if (language == RAD_PASCAL) {
        for (size_t i = 0; i < form->events.count; ++i)
            if (strlen(form->events.items[i].handler) > 118)
                return 0;
    }

    if (!render_template(
            library_root, language,
            "forms", native&&language!=RAD_LUA?"native_header":"header",
            form, NULL, NULL, output
        ))
        return 0;

    for (size_t i = 0; i < form->count; ++i) {

        const RadComponent *c =
            &form->components[i];

        if ((unsigned)c->kind >= RAD_KIND_COUNT)
            return 0;

        if (!render_template(
                library_root,
                language,
                "components",
                kind_files[c->kind],
                form,
                c,
                NULL,
                output
            ))
            return 0;
    }

    return render_template(
        library_root,
        language,
        "forms",
        native&&language!=RAD_LUA?"native_footer":"footer",
        form,
        NULL,
        NULL,
        output
    );
}

int rad_generate(const RadForm *f,RadLanguage lang,const char *root,FILE *out){return rad_generate_target(f,lang,root,out,0);}
static int rad_export_target(
    const RadForm *form,
    RadLanguage language,
    const char *library_root,
    const char *filename, int native
)
{
    if (!filename || !*filename)
        return RAD_ERROR;

    FILE *existing = fopen(filename, "rb");

    if (existing) {
        fclose(existing);
        return RAD_EXISTS;
    }

    FILE *out = fopen(filename, native?"wbx":"wb");

    if (!out)
        return RAD_ERROR;

    int success = rad_generate_target(form,language,library_root,out,native);

    if (fclose(out) != 0)
        success = 0;

    if (!success) {
        remove(filename);
        return RAD_ERROR;
    }

    return RAD_OK;
}

int rad_export_new(const RadForm *f,RadLanguage lang,const char *root,const char *name){return rad_export_target(f,lang,root,name,0);}
int rad_export_native(const RadForm *f,RadLanguage lang,const char *root,const char *name){return rad_export_target(f,lang,root,name,1);}
