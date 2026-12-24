#include "HelpDialog.h"

#include "Dialog.h"

CHelpDialog* pHelpDialog;

static const char s_helpText[] = "{BB9999}F1\t{BBBBBB}Display this help dialog\n"
                                 "{BB9999}Tab\t{BBBBBB}Display the scoreboard\n"
                                 "{BB9999}F4\t{BBBBBB}Allows you to change class next time you respawn\n"
                                 "{BB9999}F5\t{BBBBBB}Show bandwidth statistics\n"
                                 "{BB9999}F7\t{BBBBBB}Toggle the chat box\n"
                                 "{BB9999}F8\t{BBBBBB}Take a screenshot\n"
                                 "{BB9999}F9\t{BBBBBB}Toggle the deathwindow\n"
                                 "{BB9999}T/F6\t{BBBBBB}Allows you to enter a chat message\n"
                                 "{BB9999}G\t{BBBBBB}Enter vehicle as passenger\n";

void CHelpDialog::Show()
{
    if (pDialog && !pDialog->IsActive())
        pDialog->Show(1, DIALOG_STYLE_MSGBOX, "SA-MP Keys:", s_helpText, "OK", "", FALSE);
}
