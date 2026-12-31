#include <kolibrios/syscall.h>
#include <stddef.h>
#include <string.h>

typedef struct {
    int kind;
    unsigned id;
    int x, y, w, h;
    const char *name;
    const char *caption;
} RadWidget;

static const char form_title[] = @TITLE@;
enum { FORM_BG=@BG@, FORM_ACCENT=@ACCENT@, FORM_BUTTON=@BUTTON@, FORM_TEXT=@TEXT@ };

enum {
    FORM_WIDTH = @WIDTH@,
    FORM_HEIGHT = @HEIGHT@
};

static const RadWidget widgets[] = {
