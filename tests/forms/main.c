/* the test's program: its form made from Form1.xfm, run; the edit field's text when it ends */
#include <stdio.h>
#include "forms.h"

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (ax_init(argc, argv))
        return 1;
    Application_CreateForms();
    ax_run();
    printf("ended: %s\n", ax_text(Form1.Edit1));
    ax_done();
    return 0;
}
