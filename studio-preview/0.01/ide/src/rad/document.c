#include "document.h"

#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

/*
 * Geometry limit derives from the native
 * window/coordinate representation.
 */
#define RAD_MAX_DIMENSION 32000

static char *duplicate(const char *value)
{
    size_t n = strlen(value);

    char *copy = malloc(n + 1);

    if (copy)
        memcpy(copy, value, n + 1);

    return copy;
}

static int replace_string(
    char **target,
    const char *value
)
{
    char *copy = duplicate(value);

    if (!copy)
        return 0;

    free(*target);
    *target = copy;

    return 1;
}

static int equal_identifier(
    const char *a,
    const char *b
)
{
    while (*a && *b) {

        if (tolower((unsigned char)*a) !=
            tolower((unsigned char)*b))
            return 0;

        ++a;
        ++b;
    }

    return *a == *b;
}

static int valid_identifier(const char *s)
{
    if (!s || !*s)
        return 0;

    if (*s != '_' &&
        !(*s >= 'A' && *s <= 'Z') &&
        !(*s >= 'a' && *s <= 'z'))
        return 0;

    for (++s; *s; ++s) {

        if (*s != '_' &&
            !(*s >= 'A' && *s <= 'Z') &&
            !(*s >= 'a' && *s <= 'z') &&
            !(*s >= '0' && *s <= '9'))
            return 0;
    }

    return 1;
}

static int unsigned_number(
    const char *s,
    unsigned long limit,
    unsigned long *value
)
{
    unsigned long n = 0;

    if (!s || !*s)
        return 0;

    while (*s) {

        if (*s < '0' || *s > '9')
            return 0;

        unsigned long digit = (unsigned long)(*s++ - '0');

        if (digit > limit ||
            n > (limit - digit) / 10)
            return 0;

        n = n * 10 + digit;
    }

    *value = n;

    return 1;
}

static int valid_geometry(
    const RadForm *form,
    const RadComponent *component
)
{
    return component->x >= 0 &&
           component->y >= 0 &&
           component->width > 0 &&
           component->height > 0 &&
           component->x <= form->width &&
           component->y <= form->height &&
           component->width <=
               form->width - component->x &&
           component->height <=
               form->height - component->y;
}

const char *rad_property_text(
    const RadForm *form,
    int selected,
    RadProperty property,
    char *number,
    size_t size
)
{
    if (!form || !number || !size)
        return "";

    if (selected < 0) {

        switch (property) {

        case RAD_PROP_TITLE:
            return form->title;

        case RAD_PROP_WIDTH:
            snprintf(number, size, "%d", form->width);
            break;

        case RAD_PROP_HEIGHT:
            snprintf(number, size, "%d", form->height);
            break;

        case RAD_PROP_BACKGROUND: snprintf(number,size,"%06X",form->background);break;
        case RAD_PROP_ACCENT: snprintf(number,size,"%06X",form->accent);break;
        case RAD_PROP_BUTTON_COLOR: snprintf(number,size,"%06X",form->button);break;
        case RAD_PROP_TEXT_COLOR: snprintf(number,size,"%06X",form->text);break;
        case RAD_PROP_COUNT:
            snprintf(
                number, size, "%lu",
                (unsigned long)form->count
            );
            break;

        default:
            return "";
        }

        return number;
    }

    if ((size_t)selected >= form->count)
        return "";

    const RadComponent *c =
        &form->components[selected];

    switch (property) {

    case RAD_PROP_NAME:
        return c->name;

    case RAD_PROP_CAPTION:
        return c->caption;

    case RAD_PROP_KIND:
        return rad_kind_name(c->kind);

    case RAD_PROP_X:
        snprintf(number, size, "%d", c->x);
        break;

    case RAD_PROP_Y:
        snprintf(number, size, "%d", c->y);
        break;

    case RAD_PROP_WIDTH:
        snprintf(number, size, "%d", c->width);
        break;

    case RAD_PROP_HEIGHT:
        snprintf(number, size, "%d", c->height);
        break;

    case RAD_PROP_ID:
        snprintf(number, size, "%u", c->id);
        break;

    default:
        return "";
    }

    return number;
}

int rad_property_set(
    RadForm *form,
    int selected,
    RadProperty property,
    const char *value
)
{
    unsigned long number;

    if (!form || !value)
        return 0;

    if (selected < 0) {
        if(property>=RAD_PROP_BACKGROUND&&property<=RAD_PROP_TEXT_COLOR){
            if(*value=='#')value++;if(strlen(value)!=6)return 0;unsigned rgb=0;
            for(int i=0;i<6;i++){unsigned char c=value[i];if(!isxdigit(c))return 0;rgb=(rgb<<4)|(unsigned)(isdigit(c)?c-'0':tolower(c)-'a'+10);}
            unsigned *field=property==RAD_PROP_BACKGROUND?&form->background:property==RAD_PROP_ACCENT?&form->accent:property==RAD_PROP_BUTTON_COLOR?&form->button:&form->text;
            *field=rgb;return 1;
        }

        if (property == RAD_PROP_TITLE)
            return *value &&
                   replace_string(&form->title, value);

        if (property != RAD_PROP_WIDTH &&
            property != RAD_PROP_HEIGHT)
            return 0;

        if (!unsigned_number(
                value, RAD_MAX_DIMENSION, &number
            ) || number < 32)
            return 0;

        RadForm candidate = *form;

        if (property == RAD_PROP_WIDTH)
            candidate.width = (int)number;
        else
            candidate.height = (int)number;

        /*
         * Never silently crop existing components.
         */
        for (size_t i = 0; i < form->count; ++i)
            if (!valid_geometry(
                    &candidate,
                    &form->components[i]
                ))
                return 0;

        form->width = candidate.width;
        form->height = candidate.height;

        return 1;
    }

    if ((size_t)selected >= form->count)
        return 0;

    RadComponent *c =
        &form->components[selected];

    if (property == RAD_PROP_NAME) {

        if (!valid_identifier(value))
            return 0;

        for (size_t i = 0; i < form->count; ++i) {

            if (i != (size_t)selected &&
                equal_identifier(
                    form->components[i].name,
                    value
                ))
                return 0;
        }

        return replace_string(&c->name, value);
    }

    if (property == RAD_PROP_CAPTION)
        return replace_string(&c->caption, value);

    if (!unsigned_number(
            value, RAD_MAX_DIMENSION, &number
        ))
        return 0;

    RadComponent candidate = *c;

    switch (property) {

    case RAD_PROP_X:
        candidate.x = (int)number;
        break;

    case RAD_PROP_Y:
        candidate.y = (int)number;
        break;

    case RAD_PROP_WIDTH:
        candidate.width = (int)number;
        break;

    case RAD_PROP_HEIGHT:
        candidate.height = (int)number;
        break;

    default:
        return 0;
    }

    if (!valid_geometry(form, &candidate))
        return 0;

    *c = candidate;

    return 1;
}

int rad_component_delete(
    RadForm *form,
    size_t index
)
{
    if (!form || index >= form->count)
        return 0;

    rad_events_remove_component(&form->events, form->components[index].id);
    free(form->components[index].name);
    free(form->components[index].caption);

    memmove(
        &form->components[index],
        &form->components[index + 1],
        (form->count - index - 1) *
            sizeof(RadComponent)
    );

    --form->count;

    memset(
        &form->components[form->count],
        0,
        sizeof(RadComponent)
    );

    return 1;
}

/* =========================================================
 * VERSIONED INI FORM FILE
 * ========================================================= */

int rad_form_validate(const RadForm *form)
{
    if (!form || !form->title || !form->title[0])
        return 0;

    if ((form->background | form->accent | form->button | form->text) > 0xFFFFFFU)
        return 0;

    if (form->width < 32 ||
        form->height < 32 ||
        form->width > RAD_MAX_DIMENSION ||
        form->height > RAD_MAX_DIMENSION)
        return 0;

    for (size_t i = 0; i < form->count; ++i) {

        const RadComponent *c =
            &form->components[i];

        if ((unsigned)c->kind >= RAD_KIND_COUNT ||
            c->id < 100 ||
            c->id == 65535 ||
            c->id > 0xFFFFFFU ||
            !valid_identifier(c->name) ||
            !c->caption ||
            !valid_geometry(form, c))
            return 0;

        for (size_t j = 0; j < i; ++j) {

            if (c->id == form->components[j].id ||
                equal_identifier(
                    c->name,
                    form->components[j].name
                ))
                return 0;
        }
    }

    return rad_form_events_valid(form);
}

static int write_string(
    FILE *file,
    const char *key,
    const char *value
)
{
    if (fprintf(file, "%s=", key) < 0)
        return 0;

    while (*value) {

        unsigned char ch = (unsigned char)*value++;

        if (ch == '\\') {
            if (fputs("\\\\", file) == EOF)
                return 0;
        }
        else if (ch == '\n') {
            if (fputs("\\n", file) == EOF)
                return 0;
        }
        else if (ch == '\r') {
            if (fputs("\\r", file) == EOF)
                return 0;
        }
        else if (ch == '\t') {
            if (fputs("\\t", file) == EOF)
                return 0;
        }
        else if (fputc(ch, file) == EOF)
            return 0;
    }

    return fputc('\n', file) != EOF;
}

static int write_document(
    FILE *file,
    const RadForm *form
)
{
    if (fprintf(
            file,
            "[meta]\n"
            "schema_version=%d\n"
            "\n[form]\n",
            3
        ) < 0)
        return 0;

    if (!write_string(file, "title", form->title))
        return 0;

    if (fprintf(
            file,
            "width=%d\nheight=%d\n"
            "\n[style]\nbackground=%u\naccent=%u\nbutton=%u\ntext=%u\n"
            "\n[components]\ncount=%lu\n",
            form->width, form->height, form->background, form->accent,
            form->button, form->text, (unsigned long)form->count
        ) < 0)
        return 0;

    for (size_t i = 0; i < form->count; ++i) {

        const RadComponent *c =
            &form->components[i];

        if (fprintf(
                file,
                "\n[component.%lu]\n"
                "kind=%u\n"
                "id=%u\n"
                "x=%d\n"
                "y=%d\n"
                "width=%d\n"
                "height=%d\n",
                (unsigned long)i + 1,
                (unsigned)c->kind,
                c->id,
                c->x,
                c->y,
                c->width,
                c->height
            ) < 0)
            return 0;

        if (!write_string(file, "name", c->name) ||
            !write_string(file, "caption", c->caption))
            return 0;
    }

    return !ferror(file) && (!form->events.count || rad_events_write_tail(file, &form->events));
}

/*
 * Dynamic line reader:
 * no fixed-size form content buffer.
 */
static char *read_line(FILE *file)
{
    size_t capacity = 128;
    size_t length = 0;

    char *line = malloc(capacity);

    if (!line)
        return NULL;

    int ch;

    while ((ch = fgetc(file)) != EOF && ch != '\n') {

        if (ch == 0) {
            free(line);
            return NULL;
        }

        if (length + 1 >= capacity) {

            if (capacity > SIZE_MAX / 2) {
                free(line);
                return NULL;
            }

            capacity *= 2;

            char *next = realloc(line, capacity);

            if (!next) {
                free(line);
                return NULL;
            }

            line = next;
        }

        line[length++] = (char)ch;
    }

    if (ferror(file) ||
        (ch == EOF && length == 0)) {

        free(line);
        return NULL;
    }

    if (length && line[length - 1] == '\r')
        --length;

    line[length] = '\0';

    return line;
}

static char *read_record(FILE *file)
{
    char *line;

    while ((line = read_line(file))) {

        if (line[0] &&
            line[0] != ';' &&
            line[0] != '#')
            return line;

        free(line);
    }

    return NULL;
}

static int expect_section(
    FILE *file,
    const char *expected
)
{
    char *line = read_record(file);

    if (!line)
        return 0;

    int valid = strcmp(line, expected) == 0;

    free(line);

    return valid;
}

static char *read_value(
    FILE *file,
    const char *key
)
{
    char *line = read_record(file);

    if (!line)
        return NULL;

    size_t n = strlen(key);

    if (strncmp(line, key, n) != 0 ||
        line[n] != '=') {

        free(line);
        return NULL;
    }

    char *source = line + n + 1;
    char *target = line;

    while (*source) {

        if (*source == '\\') {

            ++source;

            switch (*source) {

            case '\\':
                *target++ = '\\';
                break;

            case 'n':
                *target++ = '\n';
                break;

            case 'r':
                *target++ = '\r';
                break;

            case 't':
                *target++ = '\t';
                break;

            default:
                free(line);
                return NULL;
            }

            ++source;
        }
        else
            *target++ = *source++;
    }

    *target = '\0';

    return line;
}

static int read_number(
    FILE *file,
    const char *key,
    unsigned long limit,
    unsigned long *number
)
{
    char *value = read_value(file, key);

    int valid = unsigned_number(
        value, limit, number
    );

    free(value);

    return valid;
}

int rad_document_load(
    RadForm *form,
    const char *filename
)
{
    if (!form || !filename)
        return RAD_ERROR;

    FILE *file = fopen(filename, "rb");

    if (!file)
        return RAD_ERROR;

    RadForm next = {0};
    rad_form_default_style(&next);

    unsigned long version;
    unsigned long width;
    unsigned long height;
    unsigned long count;

    int success = 0;

    if (!expect_section(file, "[meta]") ||
        !read_number(file, "schema_version", 3, &version) ||
        (version < 1 || version > 3) ||
        !expect_section(file, "[form]"))
        goto finish;

    next.title = read_value(file, "title");

    if (!next.title ||
        !read_number(
            file, "width",
            RAD_MAX_DIMENSION, &width
        ) ||
        !read_number(
            file, "height",
            RAD_MAX_DIMENSION, &height
        ))
        goto finish;

    next.width = (int)width;
    next.height = (int)height;
    if (version == 3) {
        unsigned long bg, accent, button, text;
        if (!expect_section(file,"[style]") ||
            !read_number(file,"background",0xFFFFFFU,&bg) ||
            !read_number(file,"accent",0xFFFFFFU,&accent) ||
            !read_number(file,"button",0xFFFFFFU,&button) ||
            !read_number(file,"text",0xFFFFFFU,&text)) goto finish;
        next.background=(unsigned)bg; next.accent=(unsigned)accent;
        next.button=(unsigned)button; next.text=(unsigned)text;
    }

    if (!expect_section(file, "[components]") ||
        !read_number(file, "count", 0xFFFF00U, &count))
        goto finish;

    if (count > SIZE_MAX / sizeof(RadComponent))
        goto finish;

    if (count) {

        next.components =
            calloc((size_t)count, sizeof(RadComponent));

        if (!next.components)
            goto finish;
    }

    next.count = (size_t)count;
    next.capacity = (size_t)count;

    for (size_t i = 0; i < next.count; ++i) {

        char section[64];

        unsigned long kind, id, x, y, w, h;

        snprintf(
            section,
            sizeof(section),
            "[component.%lu]",
            (unsigned long)i + 1
        );

        if (!expect_section(file, section) ||
            !read_number(
                file, "kind",
                RAD_KIND_COUNT - 1, &kind
            ) ||
            !read_number(file, "id", 0xFFFFFFU, &id) ||
            !read_number(file, "x", RAD_MAX_DIMENSION, &x) ||
            !read_number(file, "y", RAD_MAX_DIMENSION, &y) ||
            !read_number(file, "width", RAD_MAX_DIMENSION, &w) ||
            !read_number(file, "height", RAD_MAX_DIMENSION, &h))
            goto finish;

        RadComponent *c = &next.components[i];

        c->kind = (RadKind)kind;
        c->id = (unsigned)id;

        c->x = (int)x;
        c->y = (int)y;
        c->width = (int)w;
        c->height = (int)h;

        c->name = read_value(file, "name");
        c->caption = read_value(file, "caption");

        if (!c->name || !c->caption)
            goto finish;
    }

    if (version >= 2) {
        if (!rad_events_read_tail(file, &next.events) || (version == 2 && !next.events.count))
            goto finish;
    } else {
        char *extra = read_record(file);
        if (extra) {
            free(extra);
            goto finish;
        }
    }

    if (ferror(file) || !feof(file) ||
        !rad_form_validate(&next))
        goto finish;

    success = 1;

finish:

    fclose(file);

    if (!success) {
        rad_form_free(&next);
        return RAD_ERROR;
    }

    /*
     * The old document is replaced only after
     * the new one has been fully validated.
     */
    rad_form_free(form);

    *form = next;

    return RAD_OK;
}

/* =========================================================
 * SAFE SAVE WITH RECOVERABLE BACKUP
 * ========================================================= */

static int exists(const char *filename)
{
    FILE *file = fopen(filename, "rb");

    if (!file)
        return 0;

    fclose(file);

    return 1;
}

static char *suffix_path(
    const char *filename,
    const char *suffix
)
{
    size_t a = strlen(filename);
    size_t b = strlen(suffix);

    if (a > SIZE_MAX - b - 1)
        return NULL;

    char *path = malloc(a + b + 1);

    if (!path)
        return NULL;

    memcpy(path, filename, a);
    memcpy(path + a, suffix, b + 1);

    return path;
}

static char *backup_path(const char *filename)
{
    for (unsigned long i = 1; i != 0; ++i) {

        char suffix[48];

        snprintf(
            suffix, sizeof(suffix),
            ".bak.%lu", i
        );

        char *path = suffix_path(
            filename, suffix
        );

        if (!path)
            return NULL;

        if (!exists(path))
            return path;

        free(path);
    }

    return NULL;
}

int rad_document_save(
    const RadForm *form,
    const char *filename
)
{
    if (!filename || !*filename ||
        !rad_form_validate(form))
        return RAD_ERROR;

    char *temporary =
        suffix_path(filename, ".new");

    if (!temporary)
        return RAD_ERROR;

    if (exists(temporary)) {
        free(temporary);
        return RAD_EXISTS;
    }

    FILE *file = fopen(temporary, "wb");

    if (!file) {
        free(temporary);
        return RAD_ERROR;
    }

    int success = write_document(file, form);

    if (fclose(file) != 0)
        success = 0;

    /*
     * Read the new file back before replacing
     * the original document.
     */
    RadForm verification = {0};

    if (success &&
        rad_document_load(
            &verification,
            temporary
        ) != RAD_OK)
        success = 0;

    rad_form_free(&verification);

    if (!success) {

        remove(temporary);
        free(temporary);

        return RAD_ERROR;
    }

    char *backup = NULL;

    if (exists(filename)) {

        backup = backup_path(filename);

        if (!backup ||
            rename(filename, backup) != 0) {

            free(backup);
            free(temporary);

            return RAD_ERROR;
        }
    }

    if (rename(temporary, filename) != 0) {

        if (backup)
            rename(backup, filename);

        free(backup);
        free(temporary);

        return RAD_ERROR;
    }

    free(backup);
    free(temporary);

    return RAD_OK;
}
