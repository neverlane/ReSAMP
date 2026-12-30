#include "HelpDialog.h"

#include "../../App/Input/Binds.h"
#include "Dialog.h"

#include <SDL3/SDL_stdinc.h>

#include <string>

CHelpDialog* pHelpDialog;

struct HelpLine
{
    const char* apCommands[2];
    const char* pText;
};

static const HelpLine s_aLines[] = {
    {{"showhelp"}, "Display this help dialog"},
    {{"scoreboard"}, "Display the scoreboard"},
    {{"change_class"}, "Allows you to change class next time you respawn"},
    {{"+netstats"}, "Show bandwidth statistics"},
    {{"chat_mode"}, "Toggle the chat box"},
    {{"screenshot"}, "Take a screenshot"},
    {{"deathwindow"}, "Toggle the deathwindow"},
    {{"chat_open", "chat_toggle"}, "Allows you to enter a chat message"},
    {{"+group_forward"}, "Enter vehicle as passenger"},
};

// the binds' keys, "T/F6"
static std::string GetKeysText(const HelpLine& line)
{
    std::string text;
    for (const char* pCommand : line.apCommands)
    {
        if (!pCommand)
            continue;
        for (int32 key : CBinds::GetKeysOf(pCommand))
        {
            // the joypad's have no place in the list
            if (CBinds::IsJoy(key))
                continue;
            std::string name = CBinds::GetKeyName(key);
            name[0] = SDL_toupper(name[0]);
            text += (text.empty() ? "" : "/") + name;
        }
    }
    return text.empty() ? "-" : text;
}

static std::string GetHelpText()
{
    std::string text;
    for (const HelpLine& line : s_aLines)
        text += "{BB9999}" + GetKeysText(line) + "\t{BBBBBB}" + line.pText + "\n";
    return text;
}

void CHelpDialog::Show()
{
    if (pDialog && !pDialog->IsActive())
        pDialog->Show(1, DIALOG_STYLE_MSGBOX, "SA-MP Keys:", GetHelpText().c_str(), "OK", "", FALSE);
}
