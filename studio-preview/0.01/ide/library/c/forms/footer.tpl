{-1, 0, 0, 0, 0, 0, "", ""}
};

static int skin_height = 24;

static void bar(
    int x, int y,
    int w, int h,
    unsigned color
)
{
    if (w <= 0 || h <= 0)
        return;

    _ksys4(
        SF_DRAW_RECT,
        ((unsigned long)x << 16) | (unsigned)(w - 1),
        ((unsigned long)y << 16) | (unsigned)(h - 1),
        color, 0
    );
}

static void text(
    int x, int y,
    int width,
    const char *value
)
{
    if (width < 8)
        return;

    size_t length = strlen(value);

    if (length > (size_t)(width / 8))
        length = (size_t)(width / 8);

    _ksys5(
        SF_DRAW_TEXT,
        ((unsigned long)x << 16) | (unsigned)y,
        0x10000000UL | FORM_TEXT,
        (unsigned long)value,
        0,
        (unsigned long)length
    );
}

static void paint_widget(const RadWidget *w)
{
    int x = w->x + 1;
    int y = w->y + skin_height;

    if (w->kind == 1) {
        text(x, y + 3, w->w, w->caption);
        return;
    }

    if (w->kind == 3 || w->kind == 4) {

        bar(x, y + 4, 14, 14, 0x777777);
        bar(x + 1, y + 5, 12, 12, 0xFFFFFF);

        text(x + 19, y + 3, w->w - 19, w->caption);

        return;
    }

    bar(x, y, w->w, w->h, FORM_ACCENT);

    bar(
        x + 1, y + 1,
        w->w - 2, w->h - 2,
        (w->kind == 0 || w->kind == 7) ? FORM_BUTTON : FORM_BG
    );

    text(x + 4, y + 3, w->w - 8, w->caption);
}

static void paint_form(void)
{
    _ksys1(SF_REDRAW, SSF_BEGIN_DRAW);

    _ksys5(
        SF_CREATE_WINDOW,
        (30UL << 16) | (FORM_WIDTH + 1),
        (30UL << 16) | (FORM_HEIGHT + skin_height),
        0x13000000UL | FORM_BG,
        (unsigned long)form_title,
        0
    );

    for (size_t i = 0; widgets[i].kind >= 0; ++i)
        paint_widget(&widgets[i]);

    _ksys1(SF_REDRAW, SSF_END_DRAW);
}

/* Event IDs match RadEventType. Sender 0 is the form. */
enum { EV_CREATE = 0, EV_CLOSE = 1, EV_CLICK = 2,
       EV_KEYDOWN = 4, EV_FOCUS = 6, EV_BLUR = 7 };

@EVENT_HANDLERS@
static void rad_dispatch(unsigned sender, int event_type, int value)
{
    (void)sender; (void)event_type; (void)value;
@EVENT_DISPATCH@}

static unsigned hit_widget(int x, int y)
{
    size_t n = 0;
    while (widgets[n].kind >= 0) ++n;
    while (n) {
        const RadWidget *w = &widgets[--n];
        if (x >= w->x + 1 && x < w->x + 1 + w->w &&
            y >= w->y + skin_height && y < w->y + skin_height + w->h)
            return w->id;
    }
    return 0;
}

int main(void)
{
    unsigned long skin = _ksys1(48, 4);
    unsigned focus = 0;
    if (skin > 0 && skin < 128)
        skin_height = (int)skin;

    _ksys(66, 1, 0);
    _ksys1(SF_SET_EVENTS_MASK, 0xC0000027UL);
    paint_form();
    rad_dispatch(0, EV_CREATE, 0);

    for (;;) {
        unsigned long event = _ksys0(SF_WAIT_EVENT);
        if (event == 1)
            paint_form();
        else if (event == 2) {
            unsigned long key = _ksys0(SF_GET_KEY);
            if ((key & 255) == 0) {
                /* ASCII in low byte, scan code in the next byte. */
                int value = (int)((key >> 8) & 65535);
                rad_dispatch(focus, EV_KEYDOWN, value);
            }
        } else if (event == 3) {
            unsigned id = (unsigned)(_ksys0(SF_GET_BUTTON) >> 8);
            if (id == 1) {
                if (focus) rad_dispatch(focus, EV_BLUR, 0);
                rad_dispatch(0, EV_CLOSE, 0);
                return 0;
            }
        } else if (event == 6) {
            unsigned long state = _ksys1(37, 3);
            if (state & (1UL << 8)) {
                unsigned long pos = _ksys1(37, 1);
                int x = (short)(pos >> 16);
                int y = (short)(pos & 65535);
                if (y < 0) ++x;
                if (x < 1 || x >= FORM_WIDTH + 1 ||
                    y < skin_height || y >= skin_height + FORM_HEIGHT)
                    continue;
                unsigned id = hit_widget(x, y);
                if (id != focus) {
                    if (focus) rad_dispatch(focus, EV_BLUR, 0);
                    focus = id;
                    if (focus) rad_dispatch(focus, EV_FOCUS, 0);
                }
                rad_dispatch(id, EV_CLICK, 0);
            }
        }
    }
}
