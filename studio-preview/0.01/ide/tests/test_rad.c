#include "rad/form.h"

#include <assert.h>
#include <stdio.h>

int main(int argc, char **argv)
{
    RadForm form;

    char path[512];

    const char *extensions[] = {
        "pas", "c", "lua"
    };

    assert(argc == 3);
    assert(rad_form_init(&form));

    for (int i = 0; i < RAD_KIND_COUNT; ++i)
        assert(rad_form_add(&form, (RadKind)i));

    assert(form.count == RAD_KIND_COUNT);

    rad_form_move(&form, 0, 9999, 9999);

    assert(form.components[0].x +
           form.components[0].width <= form.width);

    assert(form.components[0].y +
           form.components[0].height <= form.height);

    for (int language = 0; language < 3; ++language) {

        snprintf(
            path,
            sizeof(path),
            "%s/generated.%s",
            argv[2],
            extensions[language]
        );

        assert(rad_export_new(
            &form,
            (RadLanguage)language,
            argv[1],
            path
        ) == RAD_OK);

        assert(rad_export_new(
            &form,
            (RadLanguage)language,
            argv[1],
            path
        ) == RAD_EXISTS);

        printf("PASS: generated %s\n", path);
    }

    rad_form_free(&form);

    puts("PASS: dynamic form model");
    puts("PASS: component placement");
    puts("PASS: three language generators");
    puts("PASS: existing source protection");

    return 0;
}
