// sampfuncs 5.7.1's opcodes for the scm as a plugin, cleo isn't needed for them. Its handles (bit streams, fonts, textures,
// dialogs) are addresses in the scripts' memory, the scripts' texts are in the server's charset
#pragma once

#include "../shared/ScriptArgs.h"

#include <string>

#define MAX_TEXT 4096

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

std::string ReadString(CScript* pScript);
std::string ReadFormatted(CScript* pScript);                                     // a format string and its arguments, as 0AD3's
void WriteAny(CScript* pScript, int32 value, const char* pText = "");            // an output of no known type: a string variable gets text, anything else the number
bool IsTextLabelVariable(uint8 type);

// a number is the string's address, results may point into it
struct tStringArg
{
    char buffer[MAX_TEXT];
    char* p;
    uint32 address;            // where p is in the scripts' memory, 0 for a literal's copy
};
void ReadPointerArg(CScript* pScript, tStringArg* pArg, bool bWrite = false);
uint32 StringArgPointer(const tStringArg& arg, const char* p);
char* ReadDestination(CScript* pScript, size_t* pAvailable);            // a destination address and the room from it, NULL if it isn't writable memory
uint32 StringPointer(const char* pText);                                // a copy handed out by its address, good for the next 16 of them

std::string ToUtf8(const char* pText);
std::string FromUtf8(const char* pText);

// callbacks: the script from a label until a command ends it. That one's result, -1 if none did

enum
{
    CALLBACK_COMMAND_RETURN = 2,
    CALLBACK_HOOK_FALSE,
    CALLBACK_HOOK_TRUE,
    CALLBACK_FUNCTION_RETURN,
};
int8 RunCallback(CScript* pScript, int32 label);
bool EndCallback(CScript* pScript, int8 result);

void SetCommandParams(const char* pParams);
uint32 GetCommandParamsAddress();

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
void RenderClear();
void RenderStop();
