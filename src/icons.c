/* AESBuilder: its icons (icons.h) -- drawn on a 16x16 grid with a few strokes each.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <string.h>
#include <stdlib.h>
#include "icons.h"

typedef uint32_t px16[256];

/* colours */
#define INK     0xFF404040u
#define GREY    0xFF909090u
#define LIGHT   0xFFD8D8D8u
#define WHITE   0xFFFFFFFFu
#define PAPER   0xFFF4F4F4u
#define BLUE    0xFF2F6FC0u
#define DBLUE   0xFF1F4A8Au
#define LBLUE   0xFFBCD6F2u
#define GREEN   0xFF2EA043u
#define DGREEN  0xFF1C7A30u
#define RED     0xFFD03A3Au
#define YELLOW  0xFFF2C14Eu
#define DYELLOW 0xFFC8922Au
#define PURPLE  0xFF8A4FC0u

static void put(uint32_t *p, int x, int y, uint32_t c)
{
    if (x >= 0 && x < 16 && y >= 0 && y < 16)
        p[y * 16 + x] = c;
}

static void fill(uint32_t *p, int x, int y, int w, int h, uint32_t c)
{
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            put(p, i, j, c);
}

static void frame(uint32_t *p, int x, int y, int w, int h, uint32_t c)
{
    fill(p, x, y, w, 1, c), fill(p, x, y + h - 1, w, 1, c), fill(p, x, y, 1, h, c), fill(p, x + w - 1, y, 1, h, c);
}

static void box(uint32_t *p, int x, int y, int w, int h, uint32_t in, uint32_t edge)
{
    fill(p, x, y, w, h, in);
    frame(p, x, y, w, h, edge);
}

static void line(uint32_t *p, int x0, int y0, int x1, int y1, uint32_t c)
{
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        put(p, x0, y0, c);
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * e;
        if (e2 >= dy)
            e += dy, x0 += sx;
        if (e2 <= dx)
            e += dx, y0 += sy;
    }
}

static void disc(uint32_t *p, int cx, int cy, int r, uint32_t c)
{
    for (int y = -r; y <= r; y++)
        for (int x = -r; x <= r; x++)
            if (x * x + y * y <= r * r + r / 2)
                put(p, cx + x, cy + y, c);
}

static void ring(uint32_t *p, int cx, int cy, int r, uint32_t c)
{
    for (int y = -r; y <= r; y++)
        for (int x = -r; x <= r; x++) {
            int d = x * x + y * y;
            if (d <= r * r + r / 2 && d >= (r - 1) * (r - 1) + (r - 1) / 2)
                put(p, cx + x, cy + y, c);
        }
}

/* a filled triangle: its three corners */
static void tri(uint32_t *p, int x0, int y0, int x1, int y1, int x2, int y2, uint32_t c)
{
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            int a = (x1 - x0) * (y - y0) - (y1 - y0) * (x - x0);
            int b = (x2 - x1) * (y - y1) - (y2 - y1) * (x - x1);
            int d = (x0 - x2) * (y - y2) - (y0 - y2) * (x - x2);
            if ((a >= 0 && b >= 0 && d >= 0) || (a <= 0 && b <= 0 && d <= 0))
                put(p, x, y, c);
        }
}

/* a 3x5 font: the few letters and signs the icons need, five rows each */
static const char *const *glyph(char ch)
{
    static const struct { char c; const char *rows[5]; } f[] = {
        { 'A', { ".#.", "#.#", "###", "#.#", "#.#" } }, { 'b', { "#..", "#..", "##.", "#.#", "##." } },
        { 'c', { "...", "...", ".##", "#..", ".##" } }, { 'a', { "...", "##.", "..#", "#.#", ".##" } },
        { 'C', { ".##", "#..", "#..", "#..", ".##" } }, { 'H', { "#.#", "#.#", "###", "#.#", "#.#" } },
        { 'K', { "#.#", "#.#", "##.", "#.#", "#.#" } }, { 'O', { ".#.", "#.#", "#.#", "#.#", ".#." } },
        { '1', { ".#.", "##.", ".#.", ".#.", "###" } }, { '2', { "##.", "..#", ".#.", "#..", "###" } },
        { '{', { ".##", ".#.", "#..", ".#.", ".##" } }, { '}', { "##.", ".#.", "..#", ".#.", "##." } },
    };
    for (size_t i = 0; i < sizeof(f) / sizeof(f[0]); i++)
        if (f[i].c == ch)
            return f[i].rows;
    return NULL;
}

static void text(uint32_t *p, int x, int y, const char *s, uint32_t c)
{
    for (; *s; s++, x += 4) {
        const char *const *g = glyph(*s);
        for (int r = 0; g && r < 5; r++)
            for (int k = 0; k < 3; k++)
                if (g[r][k] == '#')
                    put(p, x + k, y + r, c);
    }
}
/* a page with its corner turned down */
static void page(uint32_t *p)
{
    fill(p, 3, 1, 8, 14, WHITE);
    fill(p, 11, 5, 3, 10, WHITE);
    line(p, 3, 1, 10, 1, GREY), line(p, 3, 1, 3, 14, GREY), line(p, 3, 14, 13, 14, GREY);
    line(p, 13, 5, 13, 14, GREY), line(p, 10, 1, 13, 4, GREY), line(p, 10, 1, 10, 4, GREY), line(p, 10, 4, 13, 4, GREY);
}

/* a window: its frame, its blue title */
static void window(uint32_t *p, int x, int y, int w, int h)
{
    box(p, x, y, w, h, WHITE, DBLUE);
    fill(p, x + 1, y + 1, w - 2, 3, BLUE);
}

static void floppy(uint32_t *p, int x, int y)
{
    box(p, x, y, 12, 12, BLUE, DBLUE);
    fill(p, x + 2, y + 1, 8, 4, WHITE);
    fill(p, x + 3, y + 7, 6, 5, LBLUE);
    fill(p, x + 6, y + 8, 2, 3, DBLUE);
}

static void plus(uint32_t *p, int x, int y, uint32_t c)
{
    fill(p, x, y + 2, 5, 1, c);
    fill(p, x + 2, y, 1, 5, c);
}

/* a database: a drum */
static void cylinder(uint32_t *p, int x, int y, int w, int h)
{
    box(p, x, y + 1, w, h - 2, YELLOW, DYELLOW);
    fill(p, x + 1, y, w - 2, 1, DYELLOW), fill(p, x + 1, y + h - 1, w - 2, 1, DYELLOW);
    fill(p, x + 1, y + h / 2, w - 2, 1, DYELLOW);
}

void icon_pixels(int id, uint32_t px[256])
{
    uint32_t *p = px;
    memset(p, 0, 256 * sizeof(uint32_t));
    switch (id) {
    case IC_NEW:
        page(p);
        plus(p, 9, 9, GREEN), plus(p, 10, 9, GREEN);
        break;
    case IC_OPEN:
        box(p, 1, 3, 9, 4, YELLOW, DYELLOW);
        tri(p, 1, 13, 4, 6, 15, 6, YELLOW);
        fill(p, 1, 6, 4, 8, YELLOW);
        line(p, 1, 13, 12, 13, DYELLOW), line(p, 4, 6, 15, 6, DYELLOW), line(p, 12, 13, 15, 6, DYELLOW);
        line(p, 1, 3, 1, 13, DYELLOW);
        break;
    case IC_SAVE:
        floppy(p, 2, 2);
        break;
    case IC_SAVEALL:
        floppy(p, 0, 0);
        floppy(p, 4, 4);
        break;
    case IC_NEWFORM:
        window(p, 1, 2, 12, 11);
        plus(p, 10, 10, GREEN);
        break;
    case IC_TOGGLE:
        window(p, 0, 1, 9, 9);
        fill(p, 7, 6, 8, 9, WHITE), frame(p, 7, 6, 8, 9, GREY);
        fill(p, 9, 8, 4, 1, GREY), fill(p, 9, 10, 3, 1, GREY), fill(p, 9, 12, 4, 1, GREY);
        break;
    case IC_RUN:
        tri(p, 4, 2, 4, 13, 13, 8, GREEN);
        line(p, 4, 2, 13, 8, DGREEN), line(p, 4, 13, 13, 8, DGREEN), line(p, 4, 2, 4, 13, DGREEN);
        break;
    case IC_PAUSE:
        box(p, 4, 3, 3, 10, BLUE, DBLUE), box(p, 9, 3, 3, 10, BLUE, DBLUE);
        break;
    case IC_STOP:
        box(p, 3, 3, 10, 10, BLUE, DBLUE);
        break;
    case IC_BUILD:                          /* a hammer */
        fill(p, 3, 3, 9, 4, GREY), frame(p, 3, 3, 9, 4, INK);
        fill(p, 7, 7, 2, 8, DYELLOW), frame(p, 7, 7, 2, 8, 0xFF8A5A1Au);
        break;
    case IC_BACK:
        tri(p, 2, 8, 8, 2, 8, 14, BLUE);
        fill(p, 8, 6, 6, 5, BLUE);
        break;
    case IC_FORWARD:
        tri(p, 14, 8, 8, 2, 8, 14, BLUE);
        fill(p, 2, 6, 6, 5, BLUE);
        break;
    case IC_ADDFILE:
        page(p);
        plus(p, 0, 9, GREEN), plus(p, 1, 9, GREEN);
        break;
    case IC_REMOVEFILE:
        page(p);
        fill(p, 0, 11, 6, 2, RED);
        break;
    case IC_STEPOVER:                       /* an arc over a line, then its arrow: the next line */
        for (int x = 2; x <= 12; x++) {
            int y = 7 - (int)(5.0 * (1.0 - (x - 7) * (x - 7) / 25.0));
            put(p, x, y, BLUE), put(p, x, y + 1, BLUE);
        }
        tri(p, 10, 6, 15, 6, 12, 10, BLUE);
        fill(p, 2, 12, 12, 2, GREY);
        break;
    case IC_STEPIN:                         /* down into a line */
        fill(p, 7, 1, 2, 7, BLUE);
        tri(p, 4, 7, 11, 7, 7, 11, BLUE);
        fill(p, 2, 12, 12, 2, GREY);
        break;
    case IC_STEPOUT:                        /* up out of a line */
        fill(p, 2, 12, 12, 2, GREY);
        fill(p, 7, 5, 2, 6, BLUE);
        tri(p, 4, 6, 11, 6, 7, 1, BLUE);
        break;
    case IC_BREAKPOINT:
        disc(p, 8, 8, 5, RED);
        break;
    case IC_GROUP:
        window(p, 0, 0, 11, 9);
        window(p, 5, 6, 11, 9);
        break;
    case IC_PROJECT:
        window(p, 1, 2, 14, 12);
        text(p, 4, 7, "C", DBLUE);
        break;
    case IC_FOLDER:
        box(p, 1, 3, 6, 3, YELLOW, DYELLOW);
        box(p, 1, 5, 14, 9, YELLOW, DYELLOW);
        break;
    case IC_FILE_C:
        page(p);
        text(p, 5, 6, "C", BLUE);
        break;
    case IC_FILE_H:
        page(p);
        text(p, 5, 6, "H", PURPLE);
        break;
    case IC_FILE_FORM:
        page(p);
        window(p, 5, 6, 7, 6);
        break;
    case IC_FILE:
        page(p);
        fill(p, 5, 6, 5, 1, GREY), fill(p, 5, 8, 6, 1, GREY), fill(p, 5, 10, 4, 1, GREY);
        break;
    case IC_GEAR:
        disc(p, 8, 8, 6, GREY);
        for (int k = 0; k < 4; k++) {
            int dx[4] = { 0, 7, 0, -7 }, dy[4] = { -7, 0, 7, 0 };
            fill(p, 7 + dx[k], 7 + dy[k], 2, 2, GREY);
        }
        disc(p, 8, 8, 2, WHITE);
        break;
    case IC_TARGET:
        ring(p, 8, 8, 7, RED), ring(p, 8, 8, 4, RED);
        disc(p, 8, 8, 1, RED);
        break;
    case IC_FORM:
        window(p, 1, 2, 14, 12);
        break;
    case IC_LABEL:
        text(p, 1, 5, "Abc", BLUE);
        break;
    case IC_EDIT:
        box(p, 0, 4, 16, 8, WHITE, GREY);
        text(p, 2, 6, "ab", INK);
        fill(p, 11, 6, 1, 4, INK);
        break;
    case IC_BUTTON:
        box(p, 0, 4, 16, 9, LIGHT, GREY);
        fill(p, 1, 11, 14, 1, GREY);
        text(p, 4, 6, "OK", INK);
        break;
    case IC_MEMO:
        box(p, 2, 1, 12, 14, WHITE, GREY);
        for (int y = 3; y < 13; y += 2)
            fill(p, 4, y, y == 11 ? 4 : 8, 1, INK);
        break;
    case IC_CHECKBOX:
        box(p, 2, 2, 12, 12, WHITE, GREY);
        line(p, 4, 8, 6, 11, GREEN), line(p, 5, 8, 7, 11, GREEN), line(p, 6, 11, 11, 4, GREEN), line(p, 7, 11, 12, 4, GREEN);
        break;
    case IC_RADIO:
        disc(p, 8, 8, 6, WHITE);
        ring(p, 8, 8, 6, GREY);
        disc(p, 8, 8, 2, BLUE);
        break;
    case IC_LISTBOX:
        box(p, 1, 1, 14, 14, WHITE, GREY);
        fill(p, 2, 5, 9, 3, LBLUE);
        for (int y = 3; y < 14; y += 3)
            fill(p, 3, y, 7, 1, INK);
        fill(p, 11, 2, 3, 12, LIGHT);
        break;
    case IC_COMBOBOX:
        box(p, 0, 4, 16, 8, WHITE, GREY);
        fill(p, 2, 7, 7, 1, INK);
        fill(p, 11, 5, 4, 6, LIGHT);
        tri(p, 11, 7, 14, 7, 12, 9, INK);
        break;
    case IC_SCROLLBAR:
        box(p, 0, 5, 16, 6, LIGHT, GREY);
        fill(p, 5, 6, 5, 4, GREY);
        tri(p, 1, 8, 3, 6, 3, 10, INK), tri(p, 14, 8, 12, 6, 12, 10, INK);
        break;
    case IC_GROUPBOX:
        frame(p, 1, 4, 14, 11, GREY);
        fill(p, 3, 2, 7, 5, 0);
        text(p, 3, 2, "Ab", BLUE);
        break;
    case IC_PANEL:
        box(p, 1, 3, 14, 10, LIGHT, GREY);
        fill(p, 1, 3, 14, 1, WHITE), fill(p, 1, 3, 1, 10, WHITE);
        break;
    case IC_MAINMENU:
        box(p, 0, 2, 16, 4, LIGHT, GREY);
        fill(p, 2, 4, 3, 1, INK), fill(p, 7, 4, 3, 1, INK);
        box(p, 1, 6, 9, 8, WHITE, GREY);
        fill(p, 3, 8, 5, 1, INK), fill(p, 3, 11, 4, 1, INK);
        break;
    case IC_POPUPMENU:
        box(p, 3, 2, 11, 12, WHITE, GREY);
        fill(p, 5, 4, 7, 1, INK), fill(p, 4, 7, 9, 2, LBLUE), fill(p, 5, 11, 6, 1, INK);
        break;
    case IC_CHECKLIST:
        box(p, 1, 1, 14, 14, WHITE, GREY);
        for (int y = 3; y < 13; y += 4) {
            frame(p, 3, y, 3, 3, GREY);
            fill(p, 8, y + 1, 5, 1, INK);
        }
        put(p, 4, 4, GREEN);
        break;
    case IC_BEVEL:
        frame(p, 2, 2, 12, 12, GREY);
        frame(p, 3, 3, 12, 12, WHITE);
        break;
    case IC_LINE:
        line(p, 2, 12, 12, 2, INK), line(p, 3, 12, 13, 2, INK);
        frame(p, 0, 11, 4, 4, BLUE), frame(p, 12, 1, 4, 4, BLUE);
        break;
    case IC_SPLITTER:
        fill(p, 1, 2, 5, 12, LBLUE), fill(p, 10, 2, 5, 12, LBLUE);
        fill(p, 7, 2, 2, 12, GREY);
        break;
    case IC_GRID:
        box(p, 0, 1, 16, 14, WHITE, GREY);
        fill(p, 1, 2, 14, 3, LIGHT), fill(p, 1, 2, 4, 12, LIGHT);
        for (int x = 5; x < 16; x += 5)
            fill(p, x, 2, 1, 12, GREY);
        for (int y = 5; y < 15; y += 3)
            fill(p, 1, y, 14, 1, GREY);
        break;
    case IC_PAINTBOX:
        box(p, 1, 1, 14, 14, WHITE, GREY);
        line(p, 3, 12, 12, 3, RED), disc(p, 5, 6, 2, BLUE), fill(p, 8, 9, 5, 4, GREEN);
        break;
    case IC_TIMER:
        disc(p, 8, 9, 6, WHITE);
        ring(p, 8, 9, 6, INK);
        line(p, 8, 9, 8, 5, INK), line(p, 8, 9, 11, 9, INK);
        fill(p, 6, 1, 5, 2, INK);
        break;
    case IC_TRACKBAR:
        fill(p, 1, 7, 14, 2, GREY);
        box(p, 6, 3, 4, 10, LIGHT, DBLUE);
        for (int x = 1; x < 16; x += 3)
            put(p, x, 14, INK);
        break;
    case IC_PROGRESS:
        box(p, 0, 5, 16, 7, WHITE, GREY);
        fill(p, 1, 6, 9, 5, GREEN);
        break;
    case IC_UPDOWN:
        box(p, 4, 1, 8, 7, LIGHT, GREY), box(p, 4, 8, 8, 7, LIGHT, GREY);
        tri(p, 6, 6, 9, 6, 8, 3, INK), tri(p, 6, 10, 9, 10, 8, 13, INK);
        break;
    case IC_PAGES:
        box(p, 1, 5, 14, 10, WHITE, GREY);
        box(p, 1, 2, 6, 4, WHITE, GREY), box(p, 7, 3, 5, 3, LIGHT, GREY);
        fill(p, 2, 5, 4, 1, WHITE);
        break;
    case IC_TABSHEET:
        box(p, 1, 2, 14, 12, WHITE, GREY);
        fill(p, 1, 2, 14, 3, LIGHT);
        break;
    case IC_STATUSBAR:
        box(p, 0, 9, 16, 5, LIGHT, GREY);
        fill(p, 6, 10, 1, 3, GREY), fill(p, 11, 10, 1, 3, GREY);
        frame(p, 0, 2, 16, 8, GREY);
        break;
    case IC_TREEVIEW:
        fill(p, 3, 3, 1, 10, GREY), fill(p, 3, 7, 4, 1, GREY), fill(p, 3, 12, 4, 1, GREY);
        box(p, 1, 1, 5, 4, YELLOW, DYELLOW), box(p, 7, 5, 6, 4, YELLOW, DYELLOW), box(p, 7, 10, 6, 4, YELLOW, DYELLOW);
        break;
    case IC_LISTVIEW:
        for (int y = 2; y < 15; y += 5)
            for (int x = 1; x < 15; x += 5)
                box(p, x, y, 4, 4, LBLUE, BLUE);
        break;
    case IC_OPENDLG:
        window(p, 0, 1, 16, 14);
        box(p, 3, 7, 4, 2, YELLOW, DYELLOW), box(p, 3, 8, 8, 5, YELLOW, DYELLOW);
        break;
    case IC_SAVEDLG:
        window(p, 0, 1, 16, 14);
        box(p, 4, 6, 8, 8, BLUE, DBLUE), fill(p, 6, 7, 4, 2, WHITE);
        break;
    case IC_CODEEDIT:
        box(p, 0, 1, 16, 14, WHITE, GREY);
        text(p, 2, 6, "{", BLUE), text(p, 11, 6, "}", BLUE);
        fill(p, 6, 8, 4, 1, INK);
        break;
    case IC_BUTTONEDIT:
        box(p, 0, 4, 16, 8, WHITE, GREY);
        fill(p, 2, 7, 6, 1, INK);
        fill(p, 10, 5, 5, 6, LIGHT);
        put(p, 11, 9, INK), put(p, 12, 9, INK), put(p, 14, 9, INK);
        break;
    case IC_SEARCHBOX:
        box(p, 0, 3, 16, 10, WHITE, GREY);
        fill(p, 2, 8, 4, 1, INK);
        ring(p, 10, 7, 2, BLUE);
        line(p, 11, 9, 13, 11, BLUE);
        break;
    case IC_SPINEDIT:
        box(p, 0, 3, 16, 10, WHITE, GREY);
        text(p, 2, 6, "12", INK);
        fill(p, 10, 4, 5, 8, LIGHT);
        tri(p, 11, 7, 13, 7, 12, 5, INK), tri(p, 11, 9, 13, 9, 12, 11, INK);
        break;
    case IC_LINKLABEL:
        text(p, 1, 5, "Abc", BLUE);
        fill(p, 1, 12, 13, 1, BLUE);
        break;
    case IC_TRAY:
        fill(p, 0, 9, 16, 6, LIGHT);
        fill(p, 0, 9, 16, 1, GREY);
        box(p, 4, 11, 3, 3, BLUE, DBLUE), box(p, 9, 11, 3, 3, GREEN, DGREEN);
        box(p, 5, 1, 10, 6, WHITE, GREY);
        put(p, 10, 7, GREY);
        break;
    case IC_OPENPIC:
    case IC_SAVEPIC:
        window(p, 0, 1, 16, 14);
        box(p, 7, 6, 8, 7, LBLUE, GREY);
        tri(p, 8, 12, 13, 12, 10, 9, GREEN), put(p, 12, 8, YELLOW);
        if (id == IC_OPENPIC)
            box(p, 1, 8, 5, 5, YELLOW, DYELLOW);
        else
            box(p, 1, 8, 5, 5, BLUE, DBLUE), fill(p, 3, 9, 1, 1, WHITE);
        break;
    case IC_PRINT:
    case IC_PRINTSETUP:
        box(p, 4, 1, 8, 6, WHITE, GREY);
        box(p, 1, 6, 14, 6, LIGHT, INK);
        box(p, 4, 10, 8, 5, WHITE, GREY);
        fill(p, 6, 12, 4, 1, INK);
        if (id == IC_PRINTSETUP)
            disc(p, 12, 12, 3, BLUE), disc(p, 12, 12, 1, WHITE);
        else
            put(p, 13, 8, GREEN);
        break;
    case IC_DATASOURCE:
        cylinder(p, 1, 2, 9, 12);
        line(p, 10, 8, 14, 8, INK), line(p, 12, 6, 14, 8, INK), line(p, 12, 10, 14, 8, INK);
        break;
    case IC_DBNAV:
        box(p, 0, 4, 16, 8, LIGHT, GREY);
        fill(p, 5, 5, 1, 6, GREY), fill(p, 10, 5, 1, 6, GREY);
        tri(p, 4, 6, 4, 10, 2, 8, INK), tri(p, 11, 6, 11, 10, 13, 8, INK);
        cylinder(p, 6, 5, 4, 6);
        break;
    case IC_DBGRID: case IC_DBTEXT: case IC_DBEDIT: case IC_DBMEMO: case IC_DBIMAGE: case IC_DBLIST: case IC_DBCOMBO:
    case IC_DBCHECK: case IC_DBRADIO: case IC_DBLOOKLIST: case IC_DBLOOKCOMBO: {
        static const int plain[] = { IC_GRID, IC_DBNAV, IC_LABEL, IC_EDIT, IC_MEMO, IC_PAINTBOX, IC_LISTBOX, IC_COMBOBOX,
                                     IC_CHECKBOX, IC_RADIO, IC_LISTBOX, IC_COMBOBOX };
        icon_pixels(plain[id - IC_DBGRID], p);
        cylinder(p, 9, 8, 7, 8);
        if (id >= IC_DBLOOKLIST)            /* (from another table) */
            ring(p, 4, 11, 3, RED), line(p, 6, 13, 8, 15, RED);
        break;
    }
    case IC_COMPONENT:
        box(p, 2, 2, 12, 12, LBLUE, BLUE);
        fill(p, 5, 5, 6, 6, BLUE);
        break;
    case IC_PIN:
        box(p, 6, 2, 5, 7, WHITE, INK);
        fill(p, 4, 9, 9, 1, INK), fill(p, 8, 10, 1, 4, INK);
        break;
    case IC_CLOSE:
        line(p, 4, 4, 11, 11, INK), line(p, 11, 4, 4, 11, INK), line(p, 5, 4, 11, 10, INK), line(p, 4, 5, 10, 11, INK);
        break;
    case IC_SEARCH:
        ring(p, 6, 6, 4, INK);
        line(p, 9, 9, 13, 13, INK), line(p, 10, 9, 14, 13, INK);
        break;
    }
}

AxControl *icons_list(AxControl *form)
{
    static AxControl *list;
    if (list)
        return list;
    list = ax_create(AX_IMAGELIST, form, "Icons");
    uint32_t px[256];
    for (int i = 0; i < IC_COUNT; i++) {
        icon_pixels(i, px);
        ax_images_add_rgba(list, px, 16, 16);
    }
    return list;
}

int icon_of_class(const char *cls)
{
    static const struct { const char *cls; int ic; } map[] = {
        { "TLabel", IC_LABEL }, { "TEdit", IC_EDIT }, { "TButton", IC_BUTTON }, { "TMemo", IC_MEMO },
        { "TCheckBox", IC_CHECKBOX }, { "TRadioButton", IC_RADIO }, { "TListBox", IC_LISTBOX },
        { "TComboBox", IC_COMBOBOX }, { "TScrollBar", IC_SCROLLBAR }, { "TGroupBox", IC_GROUPBOX },
        { "TPanel", IC_PANEL }, { "TMainMenu", IC_MAINMENU }, { "TPopupMenu", IC_POPUPMENU },
        { "TCheckListBox", IC_CHECKLIST }, { "TBevel", IC_BEVEL }, { "TLine", IC_LINE }, { "TSplitter", IC_SPLITTER },
        { "TStringGrid", IC_GRID }, { "TPaintBox", IC_PAINTBOX }, { "TTimer", IC_TIMER }, { "TTrackBar", IC_TRACKBAR },
        { "TProgressBar", IC_PROGRESS }, { "TUpDown", IC_UPDOWN }, { "TPageControl", IC_PAGES },
        { "TTabSheet", IC_TABSHEET }, { "TStatusBar", IC_STATUSBAR }, { "TTreeView", IC_TREEVIEW },
        { "TListView", IC_LISTVIEW }, { "TOpenDialog", IC_OPENDLG }, { "TSaveDialog", IC_SAVEDLG },
        { "TCodeEdit", IC_CODEEDIT },
        { "TButtonedEdit", IC_BUTTONEDIT }, { "TSearchBox", IC_SEARCHBOX }, { "TSpinEdit", IC_SPINEDIT },
        { "TLinkLabel", IC_LINKLABEL }, { "TTrayIcon", IC_TRAY }, { "TOpenPictureDialog", IC_OPENPIC },
        { "TSavePictureDialog", IC_SAVEPIC }, { "TPrintDialog", IC_PRINT }, { "TPrinterSetupDialog", IC_PRINTSETUP },
        { "TDataSource", IC_DATASOURCE }, { "TDBGrid", IC_DBGRID }, { "TDBNavigator", IC_DBNAV }, { "TDBText", IC_DBTEXT },
        { "TDBEdit", IC_DBEDIT }, { "TDBMemo", IC_DBMEMO }, { "TDBImage", IC_DBIMAGE }, { "TDBListBox", IC_DBLIST },
        { "TDBComboBox", IC_DBCOMBO }, { "TDBCheckBox", IC_DBCHECK }, { "TDBRadioGroup", IC_DBRADIO },
        { "TDBLookupListBox", IC_DBLOOKLIST }, { "TDBLookupComboBox", IC_DBLOOKCOMBO },
    };
    for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++)
        if (!strcmp(map[i].cls, cls))
            return map[i].ic;
    return IC_COMPONENT;
}
