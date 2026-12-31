#include "menu.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static int enabled(int action)
{
    return action != ACT_LANG_LUA;
}

static void check_bounds(const MenuState *state)
{
    for (int i = 0; i < state->depth; ++i) {
        MenuRect r = state->levels[i].bounds;

        assert(r.x >= 0);
        assert(r.y >= 49);
        assert(r.w > 0);
        assert(r.h > 0);
        assert(r.x + r.w <= 800);
        assert(r.y + r.h <= 560);
    }
}

static void click_top(MenuState *state, int index)
{
    MenuRect r = menu_header_rect((size_t)index);
    int action = 0;

    menu_handle_mouse(
        state,
        r.x + 5,
        r.y + 5,
        1,
        enabled,
        &action
    );

    check_bounds(state);
    assert(action == 0);
}

static int click_item(
    MenuState *state,
    int depth,
    const char *label
)
{
    MenuLevel *level = &state->levels[depth];

    for (size_t i = 0; i < level->count; ++i) {

        if (level->items[i].label &&
            strcmp(level->items[i].label, label) == 0) {

            MenuRect r = menu_row_rect(level, i);
            int action = 0;

            menu_handle_mouse(
                state,
                r.x + 5,
                r.y + 5,
                1,
                enabled,
                &action
            );

            check_bounds(state);
            return action;
        }
    }

    assert(!"Menu item not found");
    return -1;
}

int main(void)
{
    MenuState state = MENU_STATE_INIT;
    int action = 0;

    assert(menu_group_count() == 9);

    for (int i = 0; i < 9; ++i) {
        assert(menu_group((size_t)i)->count > 0);

        click_top(&state, i);

        assert(state.top == i);
        assert(state.depth == 1);
    }

    menu_reset(&state);

    /* Hover without click must not open a menu. */

    MenuRect header = menu_header_rect(0);

    menu_handle_mouse(
        &state,
        header.x + 3,
        header.y + 3,
        0,
        enabled,
        &action
    );

    assert(state.depth == 0);

    /* File: working and disabled entries. */

    click_top(&state, 0);

    assert(click_item(&state, 0, "Recent Files") == 0);
    assert(state.depth == 1);

    assert(click_item(&state, 0, "New File") == ACT_NEW);
    assert(state.depth == 0);

    click_top(&state, 0);
    assert(click_item(&state, 0, "Open File...") == ACT_OPEN);
    click_top(&state, 0);
    assert(click_item(&state, 0, "Save") == ACT_SAVE);
    click_top(&state, 4);
    assert(click_item(&state, 0, "Event Editor") == ACT_FORM_EVENTS);
    click_top(&state, 5);
    assert(click_item(&state, 0, "Component Events") == ACT_COMPONENT_EVENTS);

    click_top(&state,3);
    assert(click_item(&state,0,"New Empty Project")==ACT_PROJECT_NEW);
    click_top(&state,3);
    assert(click_item(&state,0,"Add File...")==ACT_PROJECT_ADD);
    click_top(&state,3);
    assert(click_item(&state,0,"Set Main File")==ACT_PROJECT_MAIN);
    click_top(&state,6);
    assert(click_item(&state,0,"Build / Run Main")==ACT_BUILD_MAIN);

    click_top(&state,7);
    assert(click_item(&state,0,"Rescan Toolchains")==ACT_TOOLCHAIN_RESCAN);

    /* Project -> Language */

    click_top(&state, 3);

    assert(click_item(&state, 0, "Language") == 0);
    assert(state.depth == 2);

    /* Disabled by runtime configuration. */

    assert(click_item(&state, 1, "Lua") == 0);
    assert(state.depth == 2);

    assert(click_item(&state, 1, "C") == ACT_LANG_C);
    assert(state.depth == 0);

    /* Components -> Standard -> Button */

    click_top(&state, 5);

    assert(click_item(&state, 0, "Standard") == 0);
    assert(state.depth == 2);

    assert(click_item(&state, 1, "Button") >= ACT_COMPONENT_BASE);
    assert(state.depth == 0);

    /* Click outside closes the menu. */

    click_top(&state, 4);

    menu_handle_mouse(
        &state,
        790, 550, 1,
        enabled,
        &action
    );

    assert(state.depth == 0);

    puts("PASS: nine main menus");
    puts("PASS: submenu geometry");
    puts("PASS: click and hover separation");
    puts("PASS: disabled menu items");
    puts("PASS: language submenu");
    puts("PASS: component submenu");
    puts("PASS: outside click");

    return 0;
}
