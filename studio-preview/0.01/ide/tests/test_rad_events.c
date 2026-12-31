#include "../src/rad/events.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    RadEvents a = {0};
    RadEvents b = {0};

    assert(rad_events_set(
        &a, 0, RAD_EV_CREATE, "FormCreate"
    ));

    assert(rad_events_set(
        &a, 100, RAD_EV_CLICK, "ButtonClick"
    ));

    assert(rad_events_set(
        &a, 101, RAD_EV_CHANGE, "EditChange"
    ));

    assert(rad_events_set(
        &a, 100, RAD_EV_CLICK, "Button1Click"
    ));

    assert(!rad_events_set(
        &a, 100, RAD_EV_CLICK, "bad-name"
    ));

    assert(a.count == 3);

    assert(!strcmp(
        rad_events_get(&a, 100, RAD_EV_CLICK),
        "Button1Click"
    ));

    puts("PASS: Event registration");
    puts("PASS: Event replacement");
    puts("PASS: Identifier validation");

    FILE *f = tmpfile();

    assert(f);
    assert(rad_events_write_tail(f, &a));

    rewind(f);

    assert(rad_events_read_tail(f, &b));

    fclose(f);

    assert(b.count == 3);

    assert(!strcmp(
        rad_events_get(&b, 101, RAD_EV_CHANGE),
        "EditChange"
    ));

    puts("PASS: Event document roundtrip");

    f = tmpfile();

    assert(f);

    fputs(
        "[events]\n"
        "count=1\n"
        "[event.1]\n"
        "component_id=100\n"
        "type=InvalidEvent\n"
        "handler=X\n",
        f
    );

    rewind(f);

    assert(!rad_events_read_tail(f, &b));

    fclose(f);

    assert(b.count == 3);

    puts("PASS: Invalid document isolation");

    rad_events_remove_component(&b, 100);

    assert(!rad_events_get(
        &b, 100, RAD_EV_CLICK
    ));

    assert(rad_events_set(
        &b, 101, RAD_EV_CHANGE, ""
    ));

    assert(b.count == 1);

    puts("PASS: Component event cleanup");

    f = tmpfile();

    assert(f);
    assert(rad_events_read_tail(f, &b));

    fclose(f);

    assert(!b.count && !b.items);

    puts("PASS: Legacy form compatibility");

    rad_events_free(&a);
    rad_events_free(&b);

    puts("PASS: Dynamic memory cleanup");

    return 0;
}
