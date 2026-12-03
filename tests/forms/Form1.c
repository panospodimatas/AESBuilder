/* the test's form's code: the button's handler says what the form holds, then closes it */
#include <stdio.h>
#include "Form1.h"

void Form1_Button1Click(AxControl *Sender, void *data)
{
    printf("clicked: %s, %s, checked %d, label %s in %s\n", ax_name(Sender), ax_text(Form1.Edit1),
           ax_checked(Form1.CheckBox1), ax_caption(Form1.Label1), ax_name(ax_parent(Form1.Label1)));
    ax_close(Form1.Self);
}
