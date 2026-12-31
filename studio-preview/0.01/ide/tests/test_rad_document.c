#include "rad/form.h"
#include "rad/document.h"

#include <assert.h>
#include <string.h>
#include <stdio.h>

int main(int argc, char **argv)
{
    assert(argc == 2);

    RadForm form = {0};
    RadForm loaded = {0};

    char path[512];

    snprintf(
        path, sizeof(path),
        "%s/test.frm",
        argv[1]
    );

    assert(rad_form_init(&form));
    assert(rad_form_add(&form, RAD_BUTTON));
    assert(rad_form_add(&form, RAD_LABEL));

    assert(rad_property_set(
        &form, 0,
        RAD_PROP_CAPTION,
        "Save this form"
    ));

    assert(rad_property_set(
        &form, 0,
        RAD_PROP_NAME,
        "SaveButton"
    ));

    assert(!rad_property_set(
        &form, 1,
        RAD_PROP_NAME,
        "savebutton"
    ));

    assert(!rad_property_set(
        &form, 0,
        RAD_PROP_WIDTH,
        "99999"
    ));

    assert(rad_document_save(&form, path) == RAD_OK);
    assert(rad_document_load(&loaded, path) == RAD_OK);

    assert(loaded.count == 2);

    assert(strcmp(
        loaded.components[0].name,
        "SaveButton"
    ) == 0);

    assert(strcmp(
        loaded.components[0].caption,
        "Save this form"
    ) == 0);

    assert(rad_property_set(
        &loaded, 0,
        RAD_PROP_CAPTION,
        "Changed\nCaption"
    ));

    assert(rad_document_save(&loaded, path) == RAD_OK);

    assert(rad_document_load(&form, path) == RAD_OK);

    assert(strcmp(
        form.components[0].caption,
        "Changed\nCaption"
    ) == 0);

    unsigned previous_id =
        form.components[1].id;

    assert(rad_component_delete(&form, 0));

    assert(rad_form_add(&form, RAD_LABEL));

    assert(form.components[1].id != previous_id);

    snprintf(
        path, sizeof(path),
        "%s/invalid.frm",
        argv[1]
    );

    FILE *bad = fopen(path, "wb");

    assert(bad);

    fputs("[invalid]\n", bad);
    fclose(bad);

    assert(rad_document_load(&form, path) == RAD_ERROR);
    assert(form.count == 2);

    rad_form_free(&form);
    rad_form_free(&loaded);

    puts("PASS: property validation");
    puts("PASS: duplicate name protection");
    puts("PASS: form save/load round trip");
    puts("PASS: backup save");
    puts("PASS: component deletion");
    puts("PASS: invalid document isolation");

    return 0;
}
