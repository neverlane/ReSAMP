#include "ConsoleWindow.h"

#include "../../Core/Charset.h"
#include "../../Core/Console.h"
#include "../../Core/IniFile.h"
#include "../../Core/Log.h"
#include "../Menu/ImGuiMenu.h"
#include "CmdWindow.h"

#include <SDL3/SDL.h>
#include <deque>
#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <stdio.h>
#include <string.h>

static const int CONSOLE_MAX_SUGGESTIONS = 10;

// sampfuncs' colours, argb
enum : uint32
{
    COLOUR_WINDOW = 0xff2a2a2a,
    COLOUR_SHADOW = 0x80262626,
    // the output's and the input's, inside a frame of COLOUR_FIELD_FRAME
    COLOUR_FIELD = 0xff353535,
    COLOUR_FIELD_FRAME = 0xff262626,
    COLOUR_LIST = 0xff262626,
    COLOUR_CLOSE = 0xff383838,
    COLOUR_TEXT = 0xffd5dadd,
    COLOUR_COMMAND = 0xffced2d7,
    COLOUR_SELECTION = 0x506482d2,
    COLOUR_BUTTON = 0xff3e3e3e,
    COLOUR_BUTTON_HOVERED = 0xff484f60,
    COLOUR_BUTTON_ACTIVE = 0xff3b414f,
    COLOUR_SUBMIT = 0xff434e61,
    COLOUR_SUBMIT_HOVERED = 0xff515d72,
    COLOUR_SUBMIT_ACTIVE = 0xff394253,
    // autocomplete's rows
    COLOUR_LIST_ROW = 0x1e485060,
    COLOUR_LIST_HOVERED = 0x6450596b,
    COLOUR_LIST_SELECTED = 0x78485060,
    COLOUR_SELECTED_TEXT = 0xffffffff,
    // its options dialog's
    COLOUR_OPTIONS_BORDER = 0xff202020,
    COLOUR_OPTIONS_CLOSE = 0xff383838,
    COLOUR_CHECKBOX_FRAME = 0xff353535,
    COLOUR_CHECKBOX = 0xff2a2a2a,
    COLOUR_CHECKBOX_CHECKED = 0xff3b5d91,
    COLOUR_CLOSE_HOVERED = 0xff724444,
    COLOUR_CLOSE_ACTIVE = 0xff5c3d3d,
    COLOUR_SCROLLBAR = 0xff2a2a2a,
    COLOUR_SCROLL_GRAB = 0xff434343,
    COLOUR_SCROLL_HOVERED = 0xff6a6a6a,
    COLOUR_SCROLL_ACTIVE = 0xff4e4e4e,
    COLOUR_OWNED_COMMAND = 0xff9cb2d8,
    COLOUR_ALIAS = 0xffb9d99d,
    COLOUR_VARIABLE = 0xffd9c79d,
    // over the character it replaces
    COLOUR_OVERWRITE_CARET = 0x80d5dadd,
};

// sampfuncs' sizes in pixels at CONSOLE_BASE_FONT_SIZE
static const float CONSOLE_MIN_WIDTH = 260.0f;
static const float CONSOLE_MIN_HEIGHT = 200.0f;
static const float CONSOLE_PADDING = 5.0f;
static const float CONSOLE_TITLE_HEIGHT = 22.0f;
static const float CONSOLE_SCROLLBAR = 6.0f;
static const float CONSOLE_TEXT_PADDING = 4.0f;
static const float CONSOLE_INPUT_HEIGHT = 25.0f;
static const float CONSOLE_SUBMIT_WIDTH = 60.0f;
static const float CONSOLE_GAP = 4.0f;
static const float CONSOLE_PROMPT_WIDTH = 18.0f;
static const float CONSOLE_BUTTON_WIDTH = 36.0f;
static const float CONSOLE_BUTTON_HEIGHT = 18.0f;
static const float CONSOLE_LIST_X = 19.0f;
static const float CONSOLE_LIST_WIDTH = 240.0f;

// sampfuncs' small fonts 8 (tahoma stands in) and consolas 8 bold for the title, a bit bigger to be readable
static const float CONSOLE_FONT_SIZE = 16.0f;
// a tab's column in font sizes, past the longest variable's name and value
static const float CONSOLE_COLUMN = 13.0f;

// its options dialog's
static const float OPTIONS_WIDTH = 300.0f;
static const float OPTIONS_TITLE_HEIGHT = 24.0f;
static const float OPTIONS_PADDING = 12.0f;
static const float OPTIONS_ROW_HEIGHT = 11.0f;
static const float OPTIONS_ROW_GAP = 7.0f;
static const float OPTIONS_BOX = 12.0f;
static const float OPTIONS_BOX_INSET = 2.0f;
static const char* const CONSOLE_TITLE = "{D1CEC1}console";

struct ColourRun
{
    uint32 start;
    uint32 end;
    ImU32 colour;
    bool bColumn;            // after a tab
};

struct Line
{
    std::string text;            // without the colour tags
    std::vector<ColourRun> runs;
    float width;            // at s_fMeasuredSize, < 0 until measured
};

// the window's place and size at CONSOLE_BASE_FONT_SIZE, they grow with the font as the rest
static CConVar<int32> s_aRect[4] = {
    {"con_x", 20, "Console window's place from the left", CVAR_SAVE},
    {"con_y", 20, "Console window's place from the top", CVAR_SAVE},
    {"con_width", 600, 100, 10000, "Console window's width", CVAR_SAVE},
    {"con_height", 500, 100, 10000, "Console window's height", CVAR_SAVE},
};

static std::deque<Line> s_lines;
// the oldest one's number in the console
static uint64 s_firstLine;
static bool s_bNewLines;

static bool s_bOpen;
static ImFont* s_pTextFont;
static ImFont* s_pTitleFont;

// the window's frame after it opened: its place and the focus
static bool s_bAppearing;
// its place is set again at another scale. s_aRect changes only when the user moved it, not when a small screen did
static float s_fScale;
static ImVec2 s_lastPos;
static ImVec2 s_lastSize;
static bool s_bMoved;
static bool s_bOptionsOpen;
static bool s_bOptionsAppearing;
static char s_szInput[512];
static std::vector<ConsoleCompletion> s_suggestions;
// the autocomplete row with the keyboard, -1 while the input has it
static int s_listIndex = -1;
static bool s_bEnterList;
static bool s_bFocusInput;
static bool s_bCaretToEnd;
// the history's line in the input, -1 while it's typed, and what was typed before it
static int s_historyIndex = -1;
static std::string s_historyDraft;
// insert's mode: what's typed goes over the text
static bool s_bOverwrite;
// the input as its last callback left it, and the characters typed since
static int s_lastLength;
static int s_lastCaret;
static bool s_bLastSelection;
static int s_numTyped;
// the selected lines, inclusive, -1 without
static int s_selectionAnchor = -1;
static int s_selectionEnd = -1;
// lines measured at this font size, the widest of them
static float s_fMeasuredSize;
static size_t s_numMeasured;
static float s_fMaxWidth;

static ImU32 Argb(uint32 colour)
{
    return IM_COL32((colour >> 16) & 0xff, (colour >> 8) & 0xff, colour & 0xff, colour >> 24);
}

// {RRGGBB} at text, its colour
static bool ParseColourTag(const char* text, const char* end, ImU32& colour)
{
    if (end - text < 8 || text[0] != '{' || text[7] != '}')
        return false;
    uint32 value = 0;
    for (int i = 1; i < 7; i++)
    {
        char c = text[i];
        int digit = c >= '0' && c <= '9' ? c - '0' : (c >= 'a' && c <= 'f' ? c - 'a' + 10 : (c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1));
        if (digit < 0)
            return false;
        value = value << 4 | digit;
    }
    colour = Argb(0xff000000 | value);
    return true;
}

static void AddLine(const char* text)
{
    const char* end = text + strlen(text);
    Line line;
    ImU32 colour = Argb(COLOUR_TEXT);
    uint32 runStart = 0;
    bool bColumn = false;

    line.width = -1.0f;
    line.text.reserve(end - text);
    while (text < end)
    {
        ImU32 tagColour;
        if (ParseColourTag(text, end, tagColour))
        {
            if (line.text.size() > runStart)
            {
                line.runs.push_back({runStart, (uint32)line.text.size(), colour, bColumn});
                bColumn = false;
            }
            runStart = (uint32)line.text.size();
            colour = tagColour;
            text += 8;
            continue;
        }
        // one at the start is an indent
        if (*text == '\t' && !line.text.empty())
        {
            if (line.text.size() > runStart)
                line.runs.push_back({runStart, (uint32)line.text.size(), colour, bColumn});
            line.text += *text++;
            runStart = (uint32)line.text.size();
            bColumn = true;
            continue;
        }
        line.text += *text++;
    }
    if (line.text.size() > runStart)
        line.runs.push_back({runStart, (uint32)line.text.size(), colour, bColumn});

    s_lines.push_back(std::move(line));
}

// where a run starts, x is the end of the one before it
static float GetRunStart(const ColourRun& run, float x)
{
    float column = SDL_roundf(CONSOLE_COLUMN * ImGui::GetFontSize());
    return run.bColumn ? (SDL_floorf(x / column) + 1.0f) * column : x;
}

static float MeasureLine(const Line& line)
{
    float x = 0.0f;
    for (const ColourRun& run : line.runs)
        x = GetRunStart(run, x) + ImGui::CalcTextSize(line.text.c_str() + run.start, line.text.c_str() + run.end).x;
    return x;
}

// the console's new lines in, those it dropped out
static void UpdateLines()
{
    static std::vector<std::string> s_newLines;
    s_newLines.clear();
    uint64 first = CConsole::GetLines(s_firstLine + s_lines.size(), s_newLines);
    if (first - s_firstLine >= s_lines.size())
    {
        s_lines.clear();
        s_numMeasured = 0;
        s_fMaxWidth = 0.0f;
        s_selectionAnchor = -1;
        s_selectionEnd = -1;
    }
    else if (first != s_firstLine)
    {
        int numDropped = (int)(first - s_firstLine);
        s_lines.erase(s_lines.begin(), s_lines.begin() + numDropped);
        s_numMeasured -= SDL_min(s_numMeasured, (size_t)numDropped);
        if (s_selectionAnchor >= 0)
        {
            s_selectionAnchor = SDL_max(s_selectionAnchor - numDropped, 0);
            s_selectionEnd = SDL_max(s_selectionEnd - numDropped, 0);
        }
    }
    s_firstLine = first;
    for (const std::string& line : s_newLines)
        AddLine(line.c_str());
    s_bNewLines = !s_newLines.empty();
}

static void CmdChatCommands(const char* params)
{
    CLog::Print("* Chat commands:");
    if (!pCmdWindow)
        return;
    std::vector<const char*> sorted;
    for (int i = 0; i < pCmdWindow->m_nCommandCount; i++)
        sorted.push_back(pCmdWindow->m_szCommandName[i]);
    std::sort(sorted.begin(), sorted.end(), [](const char* a, const char* b) { return strcmp(a, b) < 0; });
    for (const char* name : sorted)
        CLog::Print("/%s", name);
}

// where the user left it, once and not at each step of a drag
static void StoreRect()
{
    if (!s_bMoved)
        return;
    s_bMoved = false;
    const float aRect[4] = {s_lastPos.x, s_lastPos.y, s_lastSize.x, s_lastSize.y};
    CConsole::HoldSaving(true);
    for (int32 i = 0; i < 4; i++)
        s_aRect[i].Set((int32)SDL_roundf(aRect[i] / s_fScale));
    CConsole::HoldSaving(false);
}

void CConsoleWindow::Init()
{
    CConsole::AddCommand("chatcmds", "show all samp chat commands", CmdChatCommands, true);
}

void CConsoleWindow::Shutdown()
{
    StoreRect();
}

void CConsoleWindow::InitFonts()
{
    s_pTextFont = CImGuiMenu::AddFont("Tahoma", 400);
    s_pTitleFont = CImGuiMenu::AddFont("Consolas", 700);
}

bool CConsoleWindow::IsOpen()
{
    return s_bOpen;
}

void CConsoleWindow::SetOpen(bool bOpen)
{
    if (bOpen == s_bOpen)
        return;
    s_bOpen = bOpen;
    if (bOpen)
    {
        s_bAppearing = true;
        s_bFocusInput = true;
        s_listIndex = -1;
    }
    else
    {
        s_bOptionsOpen = false;
        StoreRect();
    }
}

static void DrawColouredText(ImDrawList* drawList, ImVec2 pos, const char* text)
{
    const char* end = text + strlen(text);
    ImU32 colour = Argb(COLOUR_TEXT);
    while (text < end)
    {
        if (ParseColourTag(text, end, colour))
        {
            text += 8;
            continue;
        }
        const char* next = text;
        ImU32 unused;
        while (next < end && !(*next == '{' && ParseColourTag(next, end, unused)))
            next++;
        drawList->AddText(pos, colour, text, next);
        pos.x += ImGui::CalcTextSize(text, next).x;
        text = next;
    }
}

static bool DrawButton(const char* id, const char* label, ImVec2 pos, ImVec2 size, uint32 colour, uint32 hovered, uint32 active)
{
    ImGui::SetCursorScreenPos(pos);
    ImGui::PushStyleColor(ImGuiCol_Button, Argb(colour));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Argb(hovered));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, Argb(active));
    ImGui::PushID(id);
    bool bPressed = ImGui::Button(label, size);
    ImGui::PopID();
    ImGui::PopStyleColor(3);
    return bPressed;
}

static std::string SelectedText()
{
    std::string text;
    int first = SDL_min(s_selectionAnchor, s_selectionEnd);
    int last = SDL_max(s_selectionAnchor, s_selectionEnd);
    for (int i = first; i <= last && i < (int)s_lines.size(); i++)
    {
        if (i > first)
            text += '\n';
        text += s_lines[i].text;
    }
    return text;
}

// the lines, selected by the mouse, copied with ctrl+c
static void DrawOutput(ImVec2 pos, ImVec2 size, float k)
{
    ImGuiIO& io = ImGui::GetIO();
    float fontSize = ImGui::GetFontSize();
    float lineHeight = fontSize;

    float frame = SDL_max(1.0f, SDL_roundf(k));
    ImGui::GetWindowDrawList()->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), Argb(COLOUR_FIELD_FRAME));
    pos = ImVec2(pos.x + frame, pos.y + frame);
    size = ImVec2(size.x - 2.0f * frame, size.y - 2.0f * frame);
    ImGui::SetCursorScreenPos(pos);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Argb(COLOUR_FIELD));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(CONSOLE_TEXT_PADDING * k, CONSOLE_TEXT_PADDING * k));
    // sampfuncs' scrollbars sit off the frame
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarPadding, frame);
    ImGui::BeginChild("##output", size, ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_HorizontalScrollbar);
    ImGui::PopStyleVar(2);

    ImGuiWindow* window = ImGui::GetCurrentWindow();
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImRect& inner = window->InnerRect;
    bool bStick = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.0f;

    UpdateLines();
    int numLines = (int)s_lines.size();

    if (fontSize != s_fMeasuredSize)
    {
        s_fMeasuredSize = fontSize;
        s_numMeasured = 0;
        s_fMaxWidth = 0.0f;
    }
    for (; s_numMeasured < s_lines.size(); s_numMeasured++)
    {
        Line& line = s_lines[s_numMeasured];
        line.width = MeasureLine(line);
        s_fMaxWidth = SDL_max(s_fMaxWidth, line.width);
    }

    // the mouse selects lines, shift+click to the anchor
    ImGuiID id = window->GetID("##lines");
    ImGui::ItemAdd(inner, id);
    bool bHovered, bHeld;
    bool bPressed = ImGui::ButtonBehavior(inner, id, &bHovered, &bHeld, ImGuiButtonFlags_PressedOnClick);
    int mouseLine = numLines ? SDL_clamp((int)SDL_floorf((io.MousePos.y - origin.y) / lineHeight), 0, numLines - 1) : -1;
    if (bPressed && mouseLine >= 0)
    {
        if (!io.KeyShift || s_selectionAnchor < 0)
            s_selectionAnchor = mouseLine;
        s_selectionEnd = mouseLine;
    }
    else if (bHeld && mouseLine >= 0 && s_selectionAnchor >= 0)
    {
        s_selectionEnd = mouseLine;
        // dragged past an edge it scrolls
        if (io.MousePos.y < inner.Min.y)
            ImGui::SetScrollY(ImGui::GetScrollY() - lineHeight);
        else if (io.MousePos.y > inner.Max.y)
            ImGui::SetScrollY(ImGui::GetScrollY() + lineHeight);
    }

    bool bFocused = ImGui::IsWindowFocused();
    if (bFocused && io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_A, false) && numLines)
    {
        s_selectionAnchor = 0;
        s_selectionEnd = numLines - 1;
    }
    if (bFocused && io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_C, false) && s_selectionAnchor >= 0)
        ImGui::SetClipboardText(SelectedText().c_str());

    int first = SDL_max(0, (int)((inner.Min.y - origin.y) / lineHeight));
    int last = SDL_min(numLines, (int)((inner.Max.y - origin.y) / lineHeight) + 1);
    int selectionFirst = SDL_min(s_selectionAnchor, s_selectionEnd);
    int selectionLast = SDL_max(s_selectionAnchor, s_selectionEnd);
    float textOffset = SDL_roundf((lineHeight - fontSize) * 0.5f);
    for (int i = first; i < last; i++)
    {
        const Line& line = s_lines[i];
        ImVec2 linePos(origin.x, origin.y + i * lineHeight);
        bool bSelected = s_selectionAnchor >= 0 && i >= selectionFirst && i <= selectionLast;
        if (bSelected)
            drawList->AddRectFilled(ImVec2(inner.Min.x, linePos.y), ImVec2(inner.Max.x, linePos.y + lineHeight), Argb(COLOUR_SELECTION));
        float x = 0.0f;
        for (const ColourRun& run : line.runs)
        {
            const char* begin = line.text.c_str() + run.start;
            const char* end = line.text.c_str() + run.end;
            x = GetRunStart(run, x);
            drawList->AddText(ImVec2(linePos.x + x, linePos.y + textOffset), bSelected ? Argb(COLOUR_SELECTED_TEXT) : run.colour, begin, end);
            x += ImGui::CalcTextSize(begin, end).x;
        }
    }
    ImGui::SetCursorScreenPos(origin);
    ImGui::Dummy(ImVec2(s_fMaxWidth, numLines * lineHeight));

    // new lines keep it at the bottom if it was there
    // page up and down from the input too
    bool bFieldKeys = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
    float page = inner.GetHeight() - lineHeight;
    if (bFieldKeys && ImGui::IsKeyPressed(ImGuiKey_PageUp))
        ImGui::SetScrollY(ImGui::GetScrollY() - page);
    if (bFieldKeys && ImGui::IsKeyPressed(ImGuiKey_PageDown))
        ImGui::SetScrollY(ImGui::GetScrollY() + page);
    bool bHome = ImGui::IsKeyPressed(ImGuiKey_Home) && (bFocused || io.KeyCtrl);
    bool bEnd = ImGui::IsKeyPressed(ImGuiKey_End) && (bFocused || io.KeyCtrl);
    if (bFocused && ImGui::IsKeyPressed(ImGuiKey_UpArrow))
        ImGui::SetScrollY(ImGui::GetScrollY() - lineHeight);
    if (bFocused && ImGui::IsKeyPressed(ImGuiKey_DownArrow))
        ImGui::SetScrollY(ImGui::GetScrollY() + lineHeight);
    if (bFocused && ImGui::IsKeyPressed(ImGuiKey_LeftArrow))
        ImGui::SetScrollX(ImGui::GetScrollX() - fontSize);
    if (bFocused && ImGui::IsKeyPressed(ImGuiKey_RightArrow))
        ImGui::SetScrollX(ImGui::GetScrollX() + fontSize);
    if (bHome)
        ImGui::SetScrollY(0.0f);
    if (bEnd || s_bAppearing || (s_bNewLines && bStick))
        ImGui::SetScrollHereY(1.0f);

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

static ImU32 SuggestionColour(eConsoleCompletion type)
{
    switch (type)
    {
        case COMPLETION_COMMAND:
            return Argb(COLOUR_OWNED_COMMAND);
        case COMPLETION_VARIABLE:
            return Argb(COLOUR_VARIABLE);
        case COMPLETION_ALIAS:
            return Argb(COLOUR_ALIAS);
        default:
            return Argb(COLOUR_COMMAND);
    }
}

// a suggestion into the input, the keyboard back to it
static void AcceptSuggestion(int index, bool bSpace)
{
    snprintf(s_szInput, sizeof(s_szInput), "%s%s", s_suggestions[index].pText, bSpace ? " " : "");
    s_listIndex = -1;
    s_bFocusInput = true;
    s_bCaretToEnd = true;
}

static void ReturnToInput()
{
    s_listIndex = -1;
    s_bFocusInput = true;
    s_bCaretToEnd = true;
}

static void ReplaceInput(ImGuiInputTextCallbackData* data, const char* text)
{
    data->DeleteChars(0, data->BufTextLen);
    data->InsertChars(0, text);
}

// a line from it edited since is a typed one
static bool IsInHistory(const char* text)
{
    const std::vector<std::string>& history = CConsole::GetHistory();
    return s_historyIndex >= 0 && s_historyIndex < (int)history.size() && history[s_historyIndex] == text;
}

static void MoveInHistory(ImGuiInputTextCallbackData* data, int step)
{
    const std::vector<std::string>& history = CConsole::GetHistory();
    if (!IsInHistory(data->Buf))
    {
        s_historyDraft = data->Buf;
        s_historyIndex = (int)history.size();
    }
    int index = s_historyIndex + step;
    if (index < 0 || history.empty())
        return;
    bool bDraft = index >= (int)history.size();
    s_historyIndex = bDraft ? -1 : index;
    ReplaceInput(data, bDraft ? s_historyDraft.c_str() : history[index].c_str());
}

// imgui's own overwriting replaces bytes, it would cut utf-8 characters
static void OverwriteTyped(ImGuiInputTextCallbackData* data)
{
    int inserted = data->BufTextLen - s_lastLength;
    if (!s_bOverwrite || !s_numTyped || s_bLastSelection || inserted <= 0 || data->CursorPos != s_lastCaret + inserted)
        return;
    size_t end = data->CursorPos;
    for (int pos = s_lastCaret; pos < data->CursorPos; pos += (int)Utf8CharLength(data->Buf + pos))
        end += Utf8CharLength(data->Buf + end);
    data->DeleteChars(data->CursorPos, (int)end - data->CursorPos);
}

static int InputCallback(ImGuiInputTextCallbackData* data)
{
    switch (data->EventFlag)
    {
        case ImGuiInputTextFlags_CallbackCompletion:
            if (!s_suggestions.empty())
                ReplaceInput(data, s_suggestions[0].pText);
            break;
        // up goes back in the history, down returns in it or goes into the list
        case ImGuiInputTextFlags_CallbackHistory:
            if (data->EventKey == ImGuiKey_UpArrow || IsInHistory(data->Buf))
                MoveInHistory(data, data->EventKey == ImGuiKey_UpArrow ? -1 : 1);
            else if (data->EventKey == ImGuiKey_DownArrow && !s_suggestions.empty())
                s_bEnterList = true;
            break;
        case ImGuiInputTextFlags_CallbackAlways:
            OverwriteTyped(data);
            if (s_bCaretToEnd)
            {
                data->CursorPos = data->SelectionStart = data->SelectionEnd = data->BufTextLen;
                s_bCaretToEnd = false;
            }
            // right at the end takes the first suggestion
            else if (ImGui::IsKeyPressed(ImGuiKey_RightArrow) && data->CursorPos == data->BufTextLen && !data->HasSelection() && !s_suggestions.empty())
                ReplaceInput(data, s_suggestions[0].pText);
            break;
        default:
            break;
    }
    s_lastLength = data->BufTextLen;
    s_lastCaret = data->CursorPos;
    s_bLastSelection = data->HasSelection();
    return 0;
}

// a block as wide as the character under it
static float GetOverwriteCaretWidth()
{
    const char* text = s_lastCaret < (int)strlen(s_szInput) ? s_szInput + s_lastCaret : " ";
    return SDL_roundf(SDL_max(ImGui::CalcTextSize(text, text + Utf8CharLength(text)).x, ImGui::GetFontSize() * 0.3f));
}

// the list has the keyboard: the input's widget is inactive, its keys come here
static void ProcessListKeys(ImGuiID id)
{
    if (s_suggestions.empty())
    {
        ReturnToInput();
        return;
    }
    s_listIndex = SDL_min(s_listIndex, (int)s_suggestions.size() - 1);

    static const ImGuiKey keys[] = {ImGuiKey_UpArrow, ImGuiKey_DownArrow,   ImGuiKey_LeftArrow, ImGuiKey_RightArrow,
                                    ImGuiKey_Enter,   ImGuiKey_KeypadEnter, ImGuiKey_Tab,       ImGuiKey_Backspace};
    for (ImGuiKey key : keys)
        ImGui::SetKeyOwner(key, id);

    ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow, ImGuiInputFlags_Repeat, id))
        s_listIndex = SDL_min(s_listIndex + 1, (int)s_suggestions.size() - 1);
    else if (ImGui::IsKeyPressed(ImGuiKey_UpArrow, ImGuiInputFlags_Repeat, id))
    {
        if (--s_listIndex < 0)
            ReturnToInput();
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_Enter, 0, id) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, 0, id) || ImGui::IsKeyPressed(ImGuiKey_Tab, 0, id) ||
             ImGui::IsKeyPressed(ImGuiKey_RightArrow, 0, id))
        AcceptSuggestion(s_listIndex, true);
    else if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, 0, id) || ImGui::IsKeyPressed(ImGuiKey_Backspace, 0, id))
        ReturnToInput();
    else if (!io.InputQueueCharacters.empty())
    {
        // typing goes on in the input
        size_t length = strlen(s_szInput);
        for (ImWchar c : io.InputQueueCharacters)
        {
            char utf8[5];
            int size = ImTextCharToUtf8(utf8, c);
            if (length + size >= sizeof(s_szInput))
                break;
            memcpy(s_szInput + length, utf8, size);
            length += size;
        }
        s_szInput[length] = '\0';
        io.InputQueueCharacters.resize(0);
        ReturnToInput();
    }
}

static void DrawSuggestions(ImVec2 pos, float k)
{
    if (s_suggestions.empty())
        return;

    float rowHeight = SDL_roundf(ImGui::GetFontSize() + 4.0f * k);
    int numRows = SDL_min((int)s_suggestions.size(), CONSOLE_MAX_SUGGESTIONS);
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(ImVec2(SDL_roundf(CONSOLE_LIST_WIDTH * k), numRows * rowHeight));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Argb(COLOUR_LIST));
    ImGui::PushStyleColor(ImGuiCol_Border, Argb(COLOUR_FIELD_FRAME));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    // a row's list is a row high
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1.0f, 1.0f));
    ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
    if (ImGui::Begin("##console_suggestions", NULL, flags))
    {
        // the selected row stays in view
        int firstRow = 0;
        if (s_listIndex >= CONSOLE_MAX_SUGGESTIONS)
            firstRow = s_listIndex - CONSOLE_MAX_SUGGESTIONS + 1;
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        ImVec2 origin = ImGui::GetCursorScreenPos();
        float width = ImGui::GetContentRegionAvail().x;
        for (int row = 0; row < numRows; row++)
        {
            int i = firstRow + row;
            ImVec2 rowPos(origin.x, origin.y + row * rowHeight);
            ImGui::SetCursorScreenPos(rowPos);
            ImGui::PushID(i);
            if (ImGui::InvisibleButton("##row", ImVec2(width, rowHeight)))
                AcceptSuggestion(i, true);
            ImGui::PopID();
            uint32 rowColour = i == s_listIndex ? COLOUR_LIST_SELECTED : (ImGui::IsItemHovered() ? COLOUR_LIST_HOVERED : COLOUR_LIST_ROW);
            drawList->AddRectFilled(rowPos, ImVec2(rowPos.x + width, rowPos.y + rowHeight), Argb(rowColour));
            drawList->AddText(ImVec2(rowPos.x + CONSOLE_TEXT_PADDING * k, rowPos.y + SDL_roundf((rowHeight - ImGui::GetFontSize()) * 0.5f)),
                              SuggestionColour(s_suggestions[i].type), s_suggestions[i].pText);
            if (s_suggestions[i].type == COMPLETION_VARIABLE)
            {
                std::string value = CConVarBase::Find(s_suggestions[i].pText)->GetText();
                float valueX = rowPos.x + width - CONSOLE_TEXT_PADDING * k - ImGui::CalcTextSize(value.c_str()).x;
                drawList->AddText(ImVec2(valueX, rowPos.y + SDL_roundf((rowHeight - ImGui::GetFontSize()) * 0.5f)), Argb(COLOUR_TEXT), value.c_str());
            }
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
}

// sampfuncs' OptionsDialog: a window of its own over the console, a checkbox a row
static void DrawOptions(ImVec2 consolePos, ImVec2 consoleSize, float k)
{
    float titleHeight = SDL_roundf(OPTIONS_TITLE_HEIGHT * k);
    float padding = SDL_roundf(OPTIONS_PADDING * k);
    float rowHeight = SDL_roundf(OPTIONS_ROW_HEIGHT * k);
    float rowGap = SDL_roundf(OPTIONS_ROW_GAP * k);
    float boxSize = SDL_roundf(OPTIONS_BOX * k);
    float inset = SDL_roundf(OPTIONS_BOX_INSET * k);
    float fontSize = ImGui::GetFontSize();
    int numOptions = 0;
    for (CConVarBase* variable = CConVarBase::GetFirst(); variable; variable = variable->GetNext())
        numOptions += variable->HasFlag(CVAR_OPTION);
    ImVec2 size(SDL_roundf(OPTIONS_WIDTH * k), titleHeight + padding + numOptions * (rowHeight + rowGap) + SDL_roundf(3.0f * k) + fontSize + padding);

    if (s_bOptionsAppearing)
    {
        ImGui::SetNextWindowPos(ImVec2(SDL_roundf(consolePos.x + (consoleSize.x - size.x) * 0.5f), SDL_roundf(consolePos.y + (consoleSize.y - size.y) * 0.5f)));
        ImGui::SetNextWindowFocus();
        s_bOptionsAppearing = false;
    }
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Argb(COLOUR_WINDOW));
    ImGui::PushStyleColor(ImGuiCol_Border, Argb(COLOUR_OPTIONS_BORDER));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar |
                             ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("##console_options", NULL, flags))
    {
        // over the console it was opened from
        ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
        ImVec2 pos = ImGui::GetWindowPos();
        ImDrawList* drawList = ImGui::GetWindowDrawList();

        drawList->AddText(ImVec2(pos.x + padding, pos.y + SDL_roundf((titleHeight - fontSize) * 0.5f)), Argb(COLOUR_TEXT), "Options");
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
        ImVec2 buttonSize(SDL_roundf(CONSOLE_BUTTON_WIDTH * k), SDL_roundf(CONSOLE_BUTTON_HEIGHT * k));
        float buttonMargin = SDL_roundf(3.0f * k);
        if (DrawButton("close", "x", ImVec2(pos.x + size.x - buttonSize.x - buttonMargin, pos.y + buttonMargin), buttonSize, COLOUR_OPTIONS_CLOSE, COLOUR_CLOSE_HOVERED,
                       COLOUR_CLOSE_ACTIVE))
            s_bOptionsOpen = false;
        ImGui::PopStyleVar();

        float y = pos.y + titleHeight + padding;
        for (CConVarBase* variable = CConVarBase::GetFirst(); variable; variable = variable->GetNext())
        {
            if (!variable->HasFlag(CVAR_OPTION))
                continue;
            bool bValue = variable->GetText() != "0";
            char label[128];
            snprintf(label, sizeof(label), "%s%s", variable->GetDescription(), variable->HasFlag(CVAR_RESTART) ? " *" : "");
            ImVec2 boxPos(pos.x + padding, SDL_roundf(y + (rowHeight - boxSize) * 0.5f));
            ImVec2 textPos(boxPos.x + boxSize + SDL_roundf(6.0f * k), SDL_roundf(y + (rowHeight - fontSize) * 0.5f));

            ImGui::SetCursorScreenPos(ImVec2(boxPos.x, y));
            ImGui::PushID(variable);
            if (ImGui::InvisibleButton("##option", ImVec2(textPos.x - boxPos.x + ImGui::CalcTextSize(label).x, rowHeight)))
                variable->Toggle();
            ImGui::PopID();

            drawList->AddRectFilled(boxPos, ImVec2(boxPos.x + boxSize, boxPos.y + boxSize), Argb(COLOUR_CHECKBOX));
            drawList->AddRect(boxPos, ImVec2(boxPos.x + boxSize, boxPos.y + boxSize), Argb(COLOUR_CHECKBOX_FRAME));
            if (bValue)
                drawList->AddRectFilled(ImVec2(boxPos.x + inset, boxPos.y + inset), ImVec2(boxPos.x + boxSize - inset, boxPos.y + boxSize - inset), Argb(COLOUR_CHECKBOX_CHECKED));
            drawList->AddText(textPos, Argb(ImGui::IsItemHovered() ? COLOUR_TEXT : COLOUR_COMMAND), label);
            y += rowHeight + rowGap;
        }
        y += SDL_roundf(3.0f * k);
        drawList->AddText(ImVec2(pos.x + padding, y), Argb(COLOUR_COMMAND), "* - requires a restart to take effect");
    }
    ImGui::End();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
}

static void DrawWindow(float k)
{
    ImGuiIO& io = ImGui::GetIO();
    float padding = SDL_roundf(CONSOLE_PADDING * k);
    float titleHeight = SDL_roundf(CONSOLE_TITLE_HEIGHT * k);
    float inputHeight = SDL_roundf(CONSOLE_INPUT_HEIGHT * k);
    float gap = SDL_roundf(CONSOLE_GAP * k);

    bool bPlaced = s_bAppearing || k != s_fScale;
    if (bPlaced)
    {
        StoreRect();
        // kept on the screen
        ImVec2 size(SDL_roundf(s_aRect[2].Get() * k), SDL_roundf(s_aRect[3].Get() * k));
        float x = SDL_clamp(SDL_roundf(s_aRect[0].Get() * k), 50.0f - size.x, io.DisplaySize.x - 50.0f);
        float y = SDL_clamp(SDL_roundf(s_aRect[1].Get() * k), 0.0f, io.DisplaySize.y - 50.0f);
        ImGui::SetNextWindowPos(ImVec2(x, y));
        ImGui::SetNextWindowSize(size);
        if (s_bAppearing)
            ImGui::SetNextWindowFocus();
        s_fScale = k;
    }
    ImGui::SetNextWindowSizeConstraints(ImVec2(SDL_roundf(CONSOLE_MIN_WIDTH * k), SDL_roundf(CONSOLE_MIN_HEIGHT * k)), ImVec2(FLT_MAX, FLT_MAX));

    ImGui::PushStyleColor(ImGuiCol_WindowBg, Argb(COLOUR_WINDOW));
    ImGui::PushStyleColor(ImGuiCol_Border, Argb(COLOUR_SHADOW));
    ImGui::PushStyleColor(ImGuiCol_Text, Argb(COLOUR_TEXT));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, Argb(COLOUR_SCROLLBAR));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, Argb(COLOUR_SCROLL_GRAB));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, Argb(COLOUR_SCROLL_HOVERED));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, Argb(COLOUR_SCROLL_ACTIVE));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, Argb(COLOUR_SELECTION));
    // no resize grip, the corner still sizes it
    ImGui::PushStyleColor(ImGuiCol_ResizeGrip, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_ResizeGripHovered, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_ResizeGripActive, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, SDL_roundf(CONSOLE_SCROLLBAR * k));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(padding, padding));

    ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings;
    std::string execute;
    bool bExecute = false;
    ImVec2 consolePos, consoleSize;
    if (ImGui::Begin("##console", NULL, flags))
    {
        ImVec2 pos = ImGui::GetWindowPos();
        ImVec2 size = ImGui::GetWindowSize();
        ImDrawList* drawList = ImGui::GetWindowDrawList();

        if (!bPlaced && (pos.x != s_lastPos.x || pos.y != s_lastPos.y || size.x != s_lastSize.x || size.y != s_lastSize.y))
        {
            s_bMoved = true;
        }
        s_lastPos = pos;
        s_lastSize = size;

        ImGui::PushFont(s_pTitleFont, 0.0f);
        DrawColouredText(drawList, ImVec2(pos.x + padding + 2.0f * k, pos.y + SDL_roundf((titleHeight + padding - ImGui::GetFontSize()) * 0.5f)), CONSOLE_TITLE);
        ImGui::PopFont();

        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
        ImVec2 buttonSize(SDL_roundf(CONSOLE_BUTTON_WIDTH * k), SDL_roundf(CONSOLE_BUTTON_HEIGHT * k));
        ImVec2 closePos(pos.x + size.x - buttonSize.x - SDL_roundf(6.0f * k), pos.y + padding);
        if (DrawButton("close", "x", closePos, buttonSize, COLOUR_CLOSE, COLOUR_CLOSE_HOVERED, COLOUR_CLOSE_ACTIVE))
            CConsoleWindow::SetOpen(false);
        if (DrawButton("options", "...", ImVec2(closePos.x - buttonSize.x, closePos.y), buttonSize, COLOUR_BUTTON, COLOUR_BUTTON_HOVERED, COLOUR_BUTTON_ACTIVE))
        {
            s_bOptionsOpen = !s_bOptionsOpen;
            s_bOptionsAppearing = s_bOptionsOpen;
        }
        ImGui::PopStyleVar();
        consolePos = pos;
        consoleSize = size;

        ImVec2 outputPos(pos.x + padding, pos.y + titleHeight + padding);
        ImVec2 outputSize(size.x - 2.0f * padding, size.y - 2.0f * padding - titleHeight - gap - inputHeight);
        DrawOutput(outputPos, outputSize, k);

        ImVec2 inputPos(pos.x + padding, pos.y + size.y - padding - inputHeight);
        float frame = SDL_max(1.0f, SDL_roundf(k));
        drawList->AddRectFilled(inputPos, ImVec2(inputPos.x + size.x - 2.0f * padding, inputPos.y + inputHeight), Argb(COLOUR_FIELD_FRAME));
        drawList->AddRectFilled(ImVec2(inputPos.x + frame, inputPos.y + frame), ImVec2(inputPos.x + size.x - 2.0f * padding - frame, inputPos.y + inputHeight - frame),
                                Argb(COLOUR_FIELD));
        // sampfuncs' centred label in the field's left padding
        float promptWidth = ImGui::CalcTextSize(">").x;
        drawList->AddText(ImVec2(inputPos.x + SDL_roundf((CONSOLE_PROMPT_WIDTH * k - promptWidth) * 0.5f), inputPos.y + SDL_roundf((inputHeight - ImGui::GetFontSize()) * 0.5f)),
                          Argb(COLOUR_TEXT), ">");

        ImGuiID listId = ImGui::GetID("##suggestions");
        CConsole::FindCompletions(s_szInput, s_suggestions);
        // a click off the windows gives the keyboard back to the input
        if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_AnyWindow))
            s_bFocusInput = true;
        // a click into the input takes the keyboard from the list
        if (s_listIndex >= 0 && ImGui::GetActiveID() == ImGui::GetID("##input"))
            s_listIndex = -1;
        if (s_listIndex >= 0)
            ProcessListKeys(listId);

        float submitWidth = SDL_roundf(CONSOLE_SUBMIT_WIDTH * k);
        float fieldX = inputPos.x + SDL_roundf(CONSOLE_PROMPT_WIDTH * k);
        ImGui::SetCursorScreenPos(ImVec2(fieldX, inputPos.y));
        ImGui::SetNextItemWidth(inputPos.x + size.x - 2.0f * padding - submitWidth - SDL_roundf(5.0f * k) - fieldX);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, SDL_roundf((inputHeight - ImGui::GetFontSize()) * 0.5f)));
        if (s_bFocusInput)
        {
            ImGui::SetKeyboardFocusHere();
            s_bFocusInput = false;
        }
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !io.KeyCtrl && !io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_Insert, false))
            s_bOverwrite = !s_bOverwrite;
        s_numTyped = io.InputQueueCharacters.Size;
        ImGuiStyle& style = ImGui::GetStyle();
        float caretSize = style.InputTextCursorSize;
        if (s_bOverwrite)
            style.InputTextCursorSize = GetOverwriteCaretWidth();
        ImGui::PushStyleColor(ImGuiCol_InputTextCursor, Argb(s_bOverwrite ? COLOUR_OVERWRITE_CARET : COLOUR_TEXT));
        ImGuiInputTextFlags inputFlags =
            ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackCompletion | ImGuiInputTextFlags_CallbackHistory | ImGuiInputTextFlags_CallbackAlways;
        if (ImGui::InputText("##input", s_szInput, sizeof(s_szInput), inputFlags, InputCallback))
            bExecute = true;
        ImGui::PopStyleColor();
        style.InputTextCursorSize = caretSize;
        ImGui::PopStyleVar();
        if (s_bEnterList)
        {
            s_bEnterList = false;
            s_listIndex = 0;
            ImGui::ClearActiveID();
        }

        // sampfuncs': inside the frame, as high as the field
        ImVec2 submitPos(inputPos.x + size.x - 2.0f * padding - submitWidth - frame, inputPos.y + frame);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
        if (DrawButton("submit", "Submit", submitPos, ImVec2(submitWidth, inputHeight - 2.0f * frame), COLOUR_SUBMIT, COLOUR_SUBMIT_HOVERED, COLOUR_SUBMIT_ACTIVE))
            bExecute = true;
        ImGui::PopStyleVar();

        if (bExecute)
        {
            execute = s_szInput;
            s_szInput[0] = '\0';
            s_historyIndex = -1;
            s_listIndex = -1;
            s_bFocusInput = true;
        }
        CConsole::FindCompletions(s_szInput, s_suggestions);
        DrawSuggestions(ImVec2(pos.x + SDL_roundf(CONSOLE_LIST_X * k), pos.y + size.y + 2.0f), k);
    }
    ImGui::End();
    ImGui::PopStyleVar(8);
    ImGui::PopStyleColor(12);
    s_bAppearing = false;

    if (s_bOptionsOpen)
        DrawOptions(consolePos, consoleSize, k);

    // after the frame's lines are drawn, clear changes them
    if (bExecute)
        CConsole::Submit(execute.c_str());
}

void CConsoleWindow::Draw(float fFontSize)
{
    if (!s_bOpen)
        return;

    // scaled as the menu, by sa-mp's chat font's height
    float k = fFontSize / CONSOLE_BASE_FONT_SIZE;
    ImGui::PushFont(s_pTextFont, SDL_roundf(CONSOLE_FONT_SIZE * k));
    DrawWindow(k);
    ImGui::PopFont();
}
