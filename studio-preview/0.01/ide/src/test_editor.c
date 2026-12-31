#include "editor.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    EditorBuffer e = {0};

    editor_init(&e, "program Test;\nbegin\nend.");
    assert(editor_validate(&e));
    assert(e.length == strlen("program Test;\nbegin\nend."));
    assert(editor_line_count(&e) == 3);

    editor_right(&e);
    editor_right(&e);
    editor_right(&e);
    assert(e.cursor == 3);

    assert(editor_insert(&e, 'X'));
    assert(e.data[3] == 'X');
    assert(editor_backspace(&e));
    assert(e.data[3] == 'g');
    assert(editor_delete(&e));
    assert(e.data[3] == 'r');

    editor_home(&e);
    assert(e.cursor == 0);
    editor_end(&e);
    assert(e.cursor == 12);

    editor_down(&e);
    assert(e.cursor == 18);
    editor_up(&e);
    assert(e.cursor == 12);

    /* Kısa satırdan geçerken hedef sütun korunmalı. */
    editor_init(&e, "abcdefgh\nxy\nabcdefgh");
    e.cursor = 7;
    editor_down(&e);
    assert(e.cursor == 11);
    editor_down(&e);
    assert(e.cursor == 19);
    editor_up(&e);
    assert(e.cursor == 11);
    editor_up(&e);
    assert(e.cursor == 7);

    /* Satır sorguları. */
    editor_init(&e, "abc\ndef\n");
    assert(editor_line_count(&e) == 3);
    assert(editor_line_start(&e, 0) == 0);
    assert(editor_line_start(&e, 1) == 4);
    assert(editor_line_start(&e, 2) == 8);
    assert(editor_line_end(&e, 0) == 3);
    assert(editor_line_end(&e, 1) == 7);
    assert(editor_line_end(&e, 2) == 8);

    e.cursor = 5;
    assert(editor_current_line(&e) == 1);
    assert(editor_current_column(&e) == 1);

    /* Metin ekleme. */
    editor_init(&e, "abcd");
    e.cursor = 2;
    assert(editor_insert_text(&e, "XYZ"));
    assert(strcmp(e.data, "abXYZcd") == 0);
    assert(e.cursor == 5);

    /* Sınır ve boş tampon davranışı. */
    editor_init(&e, "");
    assert(!editor_backspace(&e));
    assert(!editor_delete(&e));
    assert(!editor_insert_text(&e, NULL));
    assert(editor_insert_text(&e, ""));
    assert(editor_insert(&e, 'A'));
    assert(strcmp(e.data, "A") == 0);

    editor_init(&e, "");
    for (size_t i = 0; i < EDITOR_CAPACITY - 1; ++i)
        assert(editor_insert(&e, 'a'));
    assert(e.length == EDITOR_CAPACITY - 1);
    assert(!editor_insert(&e, 'b'));
    assert(e.data[e.length] == '\0');
    assert(editor_validate(&e));
    e.cursor = EDITOR_CAPACITY;
    assert(!editor_validate(&e));

    /* Seçim aralığı ve seçili metni değiştirme. */
    editor_init(&e, "abcdef");
    e.cursor = 2;
    editor_selection_begin(&e);
    e.cursor = 5;
    assert(editor_selection_start(&e) == 2);
    assert(editor_selection_end(&e) == 5);
    assert(editor_selection_delete(&e));
    assert(strcmp(e.data, "abf") == 0);
    assert(e.cursor == 2);
    assert(!e.selection_active);

    editor_init(&e, "abcdef");
    e.cursor = 1;
    editor_selection_begin(&e);
    e.cursor = 4;
    assert(editor_insert_text(&e, "XYZ"));
    assert(strcmp(e.data, "aXYZef") == 0);
    assert(e.cursor == 4);
    assert(editor_validate(&e));

    editor_init(&e, "abcdef");
    e.cursor = 4;
    editor_selection_begin(&e);
    e.cursor = 2;
    assert(editor_backspace(&e));
    assert(strcmp(e.data, "abef") == 0);
    assert(e.cursor == 2);

    /* The buffer grows beyond 16 KiB but releases on a small reload. */
    assert(editor_init(&e,""));
    assert(e.capacity<=1024);
    for(size_t i=0;i<65536;++i)assert(editor_insert(&e,'x'));
    assert(e.capacity>65536&&editor_validate(&e));
    editor_history_begin(&e);assert(editor_insert(&e,'y'));
    assert(editor_undo(&e)&&e.length==65536);
    assert(editor_redo(&e)&&e.length==65537);
    assert(editor_init(&e,"small")&&e.capacity<=1024);
    e.cursor=2;
    assert(editor_insert_text(&e,e.data+2));
    assert(!strcmp(e.data,"smallall"));
    editor_free(&e);
    puts("EDITOR CORE TEST: PASS (dynamic buffer, undo/redo and release)");
    return 0;
}
