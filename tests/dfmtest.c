/* AESBuilder: dfm.c's test -- a form as Delphi writes it read, its values decoded, written back the same; values
 * set and read again.  Prints "PASS ..." or "FAIL ..." lines; exit 1 on any failure. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/dfm.h"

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

int main(void)
{
    char err[200] = "";
    DfmObj *f = dfm_read(FORM, err, sizeof(err));
    check("read", f != NULL);
    if (!f) {
        printf("   %s\n", err);
        return 1;
    }
    check_str("form class", f->cls, "TForm1");
    check("form children", f->nkids == 6);
    char *s = dfm_string(f, "Caption");
    check_str("quoted quote", s, "It's a form");
    free(s);
    check("ClientWidth", dfm_int(f, "ClientWidth", 0) == 400);
    check_str("event", dfm_get(f, "OnCreate"), "FormCreate");
    s = dfm_string(dfm_find(f, "Label1"), "Caption");
    check_str("#nnn as UTF-8", s, "\xCE\x9A\xCE\xB1\xCE\xBB\xCE\xB7\xCE\xBC\xCE\xAD\xCF\x81\xCE\xB1 (Greek)");
    free(s);
    s = dfm_strings(dfm_find(f, "ListBox1"), "Items.Strings");
    check_str("Items.Strings", s, "One\nTwo, with 'quotes'\nThree\ttab");
    free(s);
    s = dfm_strings(dfm_find(f, "Memo1"), "Lines.Strings");
    check_str("a string over two lines", s, "A long line that Delphi breaks in two pieces");
    free(s);
    check_str("a set", dfm_get(dfm_find(f, "ListBox1"), "Anchors"), "[akLeft, akTop, akBottom]");
    check("a nested child", dfm_find(f, "Button1") && dfm_find(f, "Button1")->parent == dfm_find(f, "Panel1"));
    check("a boolean", dfm_bool(dfm_find(f, "Button1"), "Default", 0) == 1);

    char *w = dfm_write(f);
    check_str("written back as read", w, FORM);
    free(w);

    /* changes */
    DfmObj *lb = dfm_find(f, "ListBox1");
    dfm_set_strings(lb, "Items.Strings", "Alpha\n\xCE\x92\xCE\xAE\xCF\x84\xCE\xB1\nIt's");
    s = dfm_strings(lb, "Items.Strings");
    check_str("strings set and read", s, "Alpha\n\xCE\x92\xCE\xAE\xCF\x84\xCE\xB1\nIt's");
    free(s);
    check_str("strings as Delphi writes them", dfm_get(lb, "Items.Strings"), "(\n'Alpha'\n#914#942#964#945\n'It''s')");
    dfm_set_string(f, "Caption", "Tab\there");
    check_str("a control character", dfm_get(f, "Caption"), "'Tab'#9'here'");
    dfm_set(f, "OnCreate", NULL);
    check("removed", dfm_get(f, "OnCreate") == NULL);
    char name[64];
    dfm_unique_name(f, "TButton", name, sizeof(name));
    check_str("a unique name", name, "Button2");
    DfmObj *b2 = dfm_new("TButton", name);
    dfm_add(dfm_find(f, "Panel1"), b2, 0);
    check("added first", dfm_find(f, "Panel1")->kids[0] == b2 && dfm_index(b2) == 0);
    DfmObj *c = dfm_clone(f);
    char *w1 = dfm_write(f), *w2 = dfm_write(c);
    check("a clone writes the same", !strcmp(w1, w2));
    free(w1), free(w2);
    dfm_detach(b2);
    dfm_free(b2);
    check("detached", dfm_find(f, "Button2") == NULL);
    w = dfm_write(f);
    DfmObj *again = dfm_read(w, err, sizeof(err));
    char *w3 = again ? dfm_write(again) : NULL;
    check("written, read, written: the same", w3 && !strcmp(w, w3));
    free(w), free(w3);
    check("an error's line", !dfm_read("object A: TForm\r\n  Caption 'x'\r\nend\r\n", err, sizeof(err)) &&
                             strstr(err, "line 2") != NULL);
    dfm_free(again), dfm_free(c), dfm_free(f);
    printf(failed ? "%d failed\n" : "all passed\n", failed);
    return failed != 0;
}
