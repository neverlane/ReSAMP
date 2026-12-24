// sampfuncs 5.7.1's opcodes for the scm as a plugin, cleo isn't needed for them. Its handles (bit streams, fonts, textures,
// dialogs) are addresses in the scripts' memory, the scripts' texts are in the server's charset
#pragma once

#include "../shared/ScriptArgs.h"

#include <string>

#define MAX_TEXT 4096

// from OnLoad on
extern ISamp* g_samp;
extern ISampScreen* g_screen;

struct tCommand
{
    uint16 opcode;
    ReSAMPScriptProc proc;
};
void RegisterCommands(const tCommand* commands, size_t count);
template <size_t N>
void RegisterCommands(const tCommand (&commands)[N])
{
    RegisterCommands(commands, N);
}

// arguments

std::string ReadString(CScript* pScript);
// a format string and its arguments, as 0AD3's
std::string ReadFormatted(CScript* pScript);
// an output of no known type: a string variable gets text, anything else the number
void WriteAny(CScript* pScript, int32 value, const char* pText = "");
bool IsTextLabelVariable(uint8 type);

// a number is the string's address, results may point into it
struct tStringArg
{
    char buffer[MAX_TEXT];
    char* p;
    // where p is in the scripts' memory, 0 for a literal's copy
    uint32 address;
};
void ReadPointerArg(CScript* pScript, tStringArg* pArg, bool bWrite = false);
// a pointer into the argument as an address
uint32 StringArgPointer(const tStringArg& arg, const char* p);
// a destination address and the room from it, NULL if it isn't writable memory
char* ReadDestination(CScript* pScript, size_t* pAvailable);
// a copy handed out by its address, good for the next 16 of them
uint32 StringPointer(const char* pText);

// the gui's and the console's texts are utf-8
std::string ToUtf8(const char* pText);
std::string FromUtf8(const char* pText);
// a name the commands are kept under

// callbacks: the script from a label until a command ends it. That one's result, -1 if none did

enum
{
    CALLBACK_COMMAND_RETURN = 2,
    CALLBACK_HOOK_FALSE,
    CALLBACK_HOOK_TRUE,
    CALLBACK_FUNCTION_RETURN,
};
int8 RunCallback(CScript* pScript, int32 label);
// false if the script isn't in one
bool EndCallback(CScript* pScript, int8 result);

// what 0B35 gives: the last chat or console command's parameters
void SetCommandParams(const char* pParams);
uint32 GetCommandParamsAddress();

// each file's commands, what goes with a script and what goes with the game

void RegisterSampCommands();
void SampScriptEnded(CScript* pScript);
void SampStop();

void RegisterScreenCommands();
void OnDialogAnswer(int32 id, int32 button, int32 item, const char* pInput);

void RegisterRakNetCommands();
bool RakNetMessage(ReSAMPNetMessage& message);
void RakNetScriptEnded(CScript* pScript);
void RakNetStop();

void RegisterMemoryCommands();
void MemoryStop();

void RegisterScriptCommands();
void ScriptCommandsProcess();
void ScriptCommandsScriptEnded(CScript* pScript);
void ScriptCommandsStop();

void RegisterDownloadCommands();
void DownloadStop();

void RegisterDialogCommands();
void DialogScriptEnded(CScript* pScript);
void DialogStop();

void RegisterRenderCommands();
void RenderDraw();
// what the commands drew is for one frame
void RenderClear();
void RenderStop();
