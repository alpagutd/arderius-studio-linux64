#include "rad/form.h"
#include "rad/document.h"
#include "sourcefile.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
    assert(argc == 3);
    RadForm f = {0}, g = {0};
    char path[512], invalid[512], out[512];
    assert(rad_form_init(&f));
    assert(rad_form_add(&f, RAD_BUTTON));
    unsigned id = f.components[0].id;
    assert(rad_form_event_set(&f, 0, RAD_EV_CREATE, "FormCreate"));
    assert(rad_form_event_set(&f, 0, RAD_EV_CLOSE, "FormClose"));
    assert(rad_form_event_set(&f, id, RAD_EV_CLICK, "ButtonClick"));
    assert(rad_form_event_set(&f, id, RAD_EV_FOCUS, "ButtonFocus"));
    assert(rad_form_event_set(&f, id, RAD_EV_BLUR, "ButtonBlur"));
    assert(rad_form_event_set(&f, id, RAD_EV_KEYDOWN, "ButtonKey"));
    assert(rad_form_event_set(&f, 0, RAD_EV_CLICK, "buttonclick")); /* same handler */
    assert(!rad_form_event_set(&f, id + 1, RAD_EV_CLICK, "Orphan"));
    assert(!rad_form_event_set(&f, id, RAD_EV_CHANGE, "Unsupported"));
    assert(!rad_form_event_set(&f, 0, RAD_EV_FOCUS, "Unsupported"));
    snprintf(path, sizeof(path), "%s/events.frm", argv[2]);
    assert(rad_document_save(&f, path) == RAD_OK);
    assert(rad_document_load(&g, path) == RAD_OK);
    assert(g.events.count == 7);
    assert(!strcmp(rad_events_get(&g.events, id, RAD_EV_CLICK), "ButtonClick"));
    char *doc = sourcefile_read(path, 16384);
    assert(doc && strstr(doc, "schema_version=3"));
    char *entry = strstr(doc, "component_id=100");
    assert(entry);
    memcpy(entry + 13, "999", 3);
    snprintf(invalid, sizeof(invalid), "%s/orphan.frm", argv[2]);
    assert(sourcefile_write(invalid, doc, strlen(doc), 0) == 1);
    free(doc);
    assert(rad_document_load(&g, invalid) == RAD_ERROR);
    assert(g.events.count == 7);
    puts("PASS: form v3 roundtrip and orphan rejection");

    const char *ext[] = {"pas", "c", "lua"};
    for (int i = 0; i < 3; ++i) {
        snprintf(out, sizeof(out), "%s/events.%s", argv[2], ext[i]);
        assert(rad_export_new(&g, (RadLanguage)i, argv[1], out) == RAD_OK);
        assert(rad_export_new(&g, (RadLanguage)i, argv[1], out) == RAD_EXISTS);
        char *source = sourcefile_read(out, 65536);
        assert(source && strstr(source, "rad_user_ButtonClick"));
        assert(!strstr(source, "rad_user_buttonclick"));
        assert(!strstr(source, "@EVENT_"));
        free(source);
    }
    puts("PASS: all three event generators, shared handler and overwrite protection");

    assert(rad_component_delete(&g, 0));
    assert(g.events.count == 3);
    assert(rad_form_add(&g, RAD_BUTTON));
    assert(!rad_events_get(&g.events, g.components[0].id, RAD_EV_CLICK));
    rad_form_free(&g); rad_form_free(&f);
    puts("PASS: component removal cleans bindings");

    snprintf(out, sizeof(out), "%s/source.txt", argv[2]);
    assert(sourcefile_write(out, "first\r\n", 7, 0) == 1);
    assert(sourcefile_write(out, "bad", 3, 0) == -1);
    char *text = sourcefile_read(out, 1024);
    assert(text && !strcmp(text, "first\n")); free(text);
    assert(sourcefile_write(out, "second", 6, 1) == 1);
    text = sourcefile_read(out, 1024);
    assert(text && !strcmp(text, "second")); free(text);
    snprintf(out, sizeof(out), "%s/source.txt.bak.1", argv[2]);
    text = sourcefile_read(out, 1024);
    assert(text && !strcmp(text, "first\n")); free(text);
    assert(!sourcefile_read(out, 4));
    puts("PASS: source read, atomic-style replace, backup and size guard");
    return 0;
}
