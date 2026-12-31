#include "events.h"

#include <stdint.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

static const char *const event_names[] = {
    "OnCreate",
    "OnClose",
    "OnClick",
    "OnChange",
    "OnKeyDown",
    "OnKeyUp",
    "OnFocus",
    "OnBlur",
    "OnResize"
};

const char *rad_event_name(RadEventType t)
{
    return (unsigned)t < RAD_EV_COUNT
        ? event_names[t] : NULL;
}

static int alpha(unsigned char c)
{
    return (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') ||
           c == '_';
}

int rad_event_identifier_valid(const char *s)
{
    if (!s || !alpha((unsigned char)*s))
        return 0;

    while (*++s)
        if (!alpha((unsigned char)*s) &&
            !(*s >= '0' && *s <= '9'))
            return 0;

    return 1;
}

static size_t find(
    const RadEvents *e,
    unsigned id,
    RadEventType t)
{
    for (size_t i = 0; i < e->count; ++i)
        if (e->items[i].component_id == id &&
            e->items[i].type == t)
            return i;

    return e->count;
}

const char *rad_events_get(
    const RadEvents *e,
    unsigned id,
    RadEventType t)
{
    size_t i = find(e, id, t);

    return i < e->count
        ? e->items[i].handler : NULL;
}

static void remove_at(RadEvents *e, size_t i)
{
    free(e->items[i].handler);

    --e->count;

    memmove(
        e->items + i,
        e->items + i + 1,
        (e->count - i) * sizeof(*e->items)
    );

    if (!e->count) {
        free(e->items);
        e->items = NULL;
        e->capacity = 0;
    }
}

int rad_events_set(
    RadEvents *e,
    unsigned id,
    RadEventType t,
    const char *name)
{
    if (!rad_event_name(t))
        return 0;

    size_t i = find(e, id, t);

    if (!name || !*name) {
        if (i < e->count)
            remove_at(e, i);

        return 1;
    }

    if (!rad_event_identifier_valid(name))
        return 0;

    char *copy = malloc(strlen(name) + 1);

    if (!copy)
        return 0;

    strcpy(copy, name);

    if (i == e->count) {

        if (e->count == e->capacity) {

            size_t n = e->capacity
                ? e->capacity * 2 : 8;

            if (n < e->capacity ||
                n > SIZE_MAX / sizeof(*e->items)) {

                free(copy);
                return 0;
            }

            void *p = realloc(
                e->items,
                n * sizeof(*e->items)
            );

            if (!p) {
                free(copy);
                return 0;
            }

            e->items = p;
            e->capacity = n;
        }

        e->items[i].component_id = id;
        e->items[i].type = t;

        ++e->count;

    } else {
        free(e->items[i].handler);
    }

    e->items[i].handler = copy;

    return 1;
}

void rad_events_remove_component(
    RadEvents *e,
    unsigned id)
{
    for (size_t i = 0; i < e->count;)
        if (e->items[i].component_id == id)
            remove_at(e, i);
        else
            ++i;
}

void rad_events_free(RadEvents *e)
{
    for (size_t i = 0; i < e->count; ++i)
        free(e->items[i].handler);

    free(e->items);

    memset(e, 0, sizeof(*e));
}

int rad_events_write_tail(
    FILE *f,
    const RadEvents *e)
{
    if (fprintf(
        f,
        "\n[events]\ncount=%lu\n",
        (unsigned long)e->count
    ) < 0)
        return 0;

    for (size_t i = 0; i < e->count; ++i) {

        const RadEventBinding *b = &e->items[i];

        if (fprintf(
            f,
            "\n[event.%lu]\n"
            "component_id=%u\n"
            "type=%s\n"
            "handler=%s\n",
            (unsigned long)(i + 1),
            b->component_id,
            rad_event_name(b->type),
            b->handler
        ) < 0)
            return 0;
    }

    return !ferror(f);
}

/* Dynamic line reader:
   1 = line, 0 = EOF, -1 = error */

static int next_line(
    FILE *f,
    char **buf,
    size_t *cap)
{
    for (;;) {

        size_t n = 0;
        int c;

        while ((c = fgetc(f)) != EOF && c != '\n') {

            if (c == 0)
                return -1;

            if (n + 1 >= *cap) {

                size_t z = *cap ? *cap * 2 : 128;

                if (z <= *cap)
                    return -1;

                char *p = realloc(*buf, z);

                if (!p)
                    return -1;

                *buf = p;
                *cap = z;
            }

            (*buf)[n++] = (char)c;
        }

        if (ferror(f))
            return -1;

        if (c == EOF && !n)
            return 0;

        if (n && (*buf)[n - 1] == '\r')
            --n;

        if (!n)
            continue;

        (*buf)[n] = 0;

        return 1;
    }
}

static int number(const char *s, size_t *v)
{
    size_t n = 0;

    if (!*s)
        return 0;

    for (; *s; ++s) {

        if (*s < '0' || *s > '9')
            return 0;

        unsigned d = (unsigned)(*s - '0');

        if (n > (SIZE_MAX - d) / 10)
            return 0;

        n = n * 10 + d;
    }

    *v = n;

    return 1;
}

int rad_events_read_tail(
    FILE *f,
    RadEvents *e)
{
    RadEvents tmp = {0};

    char *line = NULL;
    char expected[64];

    size_t cap = 0;
    size_t count = 0;
    size_t id;

    int n = next_line(f, &line, &cap);

    /* Older form without event bindings. */

    if (n == 0)
        goto success;

    if (n != 1 || strcmp(line, "[events]"))
        goto fail;

    if (next_line(f, &line, &cap) != 1 ||
        strncmp(line, "count=", 6) ||
        !number(line + 6, &count))
        goto fail;

    for (size_t i = 0; i < count; ++i) {

        snprintf(
            expected,
            sizeof(expected),
            "[event.%lu]",
            (unsigned long)(i + 1)
        );

        if (next_line(f, &line, &cap) != 1 ||
            strcmp(line, expected))
            goto fail;

        if (next_line(f, &line, &cap) != 1 ||
            strncmp(line, "component_id=", 13) ||
            !number(line + 13, &id) ||
            id > UINT_MAX)
            goto fail;

        if (next_line(f, &line, &cap) != 1 ||
            strncmp(line, "type=", 5))
            goto fail;

        int t;

        for (t = 0; t < RAD_EV_COUNT; ++t)
            if (!strcmp(line + 5, event_names[t]))
                break;

        if (t == RAD_EV_COUNT ||
            rad_events_get(
                &tmp,
                (unsigned)id,
                (RadEventType)t
            ))
            goto fail;

        if (next_line(f, &line, &cap) != 1 ||
            strncmp(line, "handler=", 8) ||
            !rad_event_identifier_valid(line + 8) ||
            !rad_events_set(
                &tmp,
                (unsigned)id,
                (RadEventType)t,
                line + 8
            ))
            goto fail;
    }

    if (next_line(f, &line, &cap) != 0)
        goto fail;

success:

    free(line);
    rad_events_free(e);
    *e = tmp;

    return 1;

fail:

    free(line);
    rad_events_free(&tmp);

    return 0;
}
