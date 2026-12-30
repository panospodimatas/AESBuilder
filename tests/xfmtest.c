/* AESBuilder: xfm.c's test -- a form as Delphi writes it read, its values decoded, written back the same; values
 * set and read again.  Prints "PASS ..." or "FAIL ..." lines; exit 1 on any failure. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/xfm.h"

static int failed;

static void check(const char *what, int ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    failed += !ok;
}

static void check_str(const char *what, const char *got, const char *want)
{
    int ok = got && !strcmp(got, want);
    if (!ok)
        printf("   got [%s] want [%s]\n", got ? got : "(null)", want);
    check(what, ok);
}

static const char FORM[] =
    "object Form1: TForm1\r\n"
    "  Left = 0\r\n"
    "  Top = 0\r\n"
    "  Caption = 'It''s a form'\r\n"
    "  ClientHeight = 300\r\n"
    "  ClientWidth = 400\r\n"
    "  Font.Name = 'Segoe UI'\r\n"
    "  OnCreate = FormCreate\r\n"
    "  object Label1: TLabel\r\n"
    "    Left = 8\r\n"
    "    Top = 8\r\n"
    "    Caption = #922#945#955#951#956#941#961#945' (Greek)'\r\n"
    "  end\r\n"
    "  object ListBox1: TListBox\r\n"
    "    Left = 8\r\n"
    "    Top = 32\r\n"
    "    Width = 120\r\n"
    "    Height = 97\r\n"
    "    Anchors = [akLeft, akTop, akBottom]\r\n"
    "    Items.Strings = (\r\n"
    "      'One'\r\n"
    "      'Two, with ''quotes'''\r\n"
    "      'Three'#9'tab')\r\n"
    "  end\r\n"
    "  object Memo1: TMemo\r\n"
    "    Left = 136\r\n"
    "    Top = 32\r\n"
    "    Lines.Strings = (\r\n"
    "      'A long line that Delphi breaks in tw' +\r\n"
    "        'o pieces')\r\n"
    "  end\r\n"
    "  object StatusBar1: TStatusBar\r\n"
    "    Panels = <\r\n"
    "      item\r\n"
    "        Width = 50\r\n"
    "      end\r\n"
    "      item\r\n"
    "        Text = 'Ready'\r\n"
    "        Width = 50\r\n"
    "      end>\r\n"
    "  end\r\n"
    "  object Image1: TImage\r\n"
    "    Picture.Data = {\r\n"
    "      0A544269746D6170\r\n"
    "      424D}\r\n"
    "  end\r\n"
    "  object Panel1: TPanel\r\n"
    "    Caption = ''\r\n"
    "    object Button1: TButton\r\n"
    "      Caption = 'OK'\r\n"
    "      Default = True\r\n"
    "      OnClick = Button1Click\r\n"
    "    end\r\n"
    "  end\r\n"
    "end\r\n";

/* a form with frames: inline ones, their inherited controls (one with its place), an inherited one outside them */
static const char FRAMES[] =
    "inherited Form1: TForm1\r\n"
    "  Left = 0\r\n"
    "  inherited Own: TButton\r\n"
    "    Caption = 'x'\r\n"
    "  end\r\n"
    "  inline First: TPart\r\n"
    "    Left = 10\r\n"
    "    inherited Edit1: TEdit [2]\r\n"
    "      Text = 'a'\r\n"
    "    end\r\n"
    "    object Mine: TLabel\r\n"
    "    end\r\n"
    "  end\r\n"
    "  inline Second: TPart [0]\r\n"
    "    inherited Inner: TPart\r\n"
    "      inherited Edit1: TEdit\r\n"
    "      end\r\n"
    "    end\r\n"
    "  end\r\n"
    "  object Edit1: TEdit\r\n"
    "  end\r\n"
    "end\r\n";

static void frames(void)
{
    char err[200];
    XfmObj *f = xfm_read(FRAMES, err, sizeof(err));
    check("a form with frames read", f != NULL);
    if (!f)
        return;
    char *w = xfm_write(f);
    check_str("frames written back as read", w, FRAMES);
    free(w);
    XfmObj *c = xfm_clone(f);
    w = xfm_write(c);
    check_str("frames cloned", w, FRAMES);
    free(w);
    xfm_free(c);
    XfmObj *first = xfm_find(f, "First");
    check("inline, inherited, object", f->inherited == 1 && first->inherited == 2 && first->kids[1]->inherited == 0);
    check("a frame's own control", xfm_of_frame(first->kids[0]) && !xfm_of_frame(first->kids[1]) && !xfm_of_frame(first) &&
                                   !xfm_of_frame(xfm_find(f, "Own")));
    check("the form's Edit1, not a frame's", xfm_find(f, "Edit1") == first->kids[0] &&
                                             xfm_find_own(f, "Edit1") == f->kids[f->nkids - 1]);
    xfm_free(f);
}

int main(void)
{
    char err[200] = "";
    XfmObj *f = xfm_read(FORM, err, sizeof(err));
    check("read", f != NULL);
    if (!f) {
        printf("   %s\n", err);
        return 1;
    }
    check_str("form class", f->cls, "TForm1");
    check("form children", f->nkids == 6);
    char *s = xfm_string(f, "Caption");
    check_str("quoted quote", s, "It's a form");
    free(s);
    check("ClientWidth", xfm_int(f, "ClientWidth", 0) == 400);
    check_str("event", xfm_get(f, "OnCreate"), "FormCreate");
    s = xfm_string(xfm_find(f, "Label1"), "Caption");
    check_str("#nnn as UTF-8", s, "\xCE\x9A\xCE\xB1\xCE\xBB\xCE\xB7\xCE\xBC\xCE\xAD\xCF\x81\xCE\xB1 (Greek)");
    free(s);
    s = xfm_strings(xfm_find(f, "ListBox1"), "Items.Strings");
    check_str("Items.Strings", s, "One\nTwo, with 'quotes'\nThree\ttab");
    free(s);
    s = xfm_strings(xfm_find(f, "Memo1"), "Lines.Strings");
    check_str("a string over two lines", s, "A long line that Delphi breaks in two pieces");
    free(s);
    check_str("a set", xfm_get(xfm_find(f, "ListBox1"), "Anchors"), "[akLeft, akTop, akBottom]");
    check("a nested child", xfm_find(f, "Button1") && xfm_find(f, "Button1")->parent == xfm_find(f, "Panel1"));
    check("a boolean", xfm_bool(xfm_find(f, "Button1"), "Default", 0) == 1);

    char *w = xfm_write(f);
    check_str("written back as read", w, FORM);
    free(w);

    /* changes */
    XfmObj *lb = xfm_find(f, "ListBox1");
    xfm_set_strings(lb, "Items.Strings", "Alpha\n\xCE\x92\xCE\xAE\xCF\x84\xCE\xB1\nIt's");
    s = xfm_strings(lb, "Items.Strings");
    check_str("strings set and read", s, "Alpha\n\xCE\x92\xCE\xAE\xCF\x84\xCE\xB1\nIt's");
    free(s);
    check_str("strings as Delphi writes them", xfm_get(lb, "Items.Strings"), "(\n'Alpha'\n#914#942#964#945\n'It''s')");
    xfm_set_string(f, "Caption", "Tab\there");
    check_str("a control character", xfm_get(f, "Caption"), "'Tab'#9'here'");
    xfm_set(f, "OnCreate", NULL);
    check("removed", xfm_get(f, "OnCreate") == NULL);
    char name[64];
    xfm_unique_name(f, "TButton", name, sizeof(name));
    check_str("a unique name", name, "Button2");
    XfmObj *b2 = xfm_new("TButton", name);
    xfm_add(xfm_find(f, "Panel1"), b2, 0);
    check("added first", xfm_find(f, "Panel1")->kids[0] == b2 && xfm_index(b2) == 0);
    XfmObj *c = xfm_clone(f);
    char *w1 = xfm_write(f), *w2 = xfm_write(c);
    check("a clone writes the same", !strcmp(w1, w2));
    free(w1), free(w2);
    xfm_detach(b2);
    xfm_free(b2);
    check("detached", xfm_find(f, "Button2") == NULL);
    w = xfm_write(f);
    XfmObj *again = xfm_read(w, err, sizeof(err));
    char *w3 = again ? xfm_write(again) : NULL;
    check("written, read, written: the same", w3 && !strcmp(w, w3));
    free(w), free(w3);
    check("an error's line", !xfm_read("object A: TForm\r\n  Caption 'x'\r\nend\r\n", err, sizeof(err)) &&
                             strstr(err, "line 2") != NULL);
    xfm_free(again), xfm_free(c), xfm_free(f);
    frames();
    printf(failed ? "%d failed\n" : "all passed\n", failed);
    return failed != 0;
}
