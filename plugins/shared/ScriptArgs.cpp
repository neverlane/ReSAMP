#include "ScriptArgs.h"

#include <Core/_crt_extensions.h>

#include <algorithm>
#include <ctype.h>
#include <stdarg.h>
#include <string.h>

IReSAMP* g_resamp;
IScripts* g_scripts;
IScriptMemory* g_memory;
int32* ScriptParams;

void InitScriptArgs(IReSAMP* resamp)
{
    g_resamp = resamp;
    g_scripts = resamp->GetScripts();
    g_memory = resamp->GetScriptMemory();
    ScriptParams = g_scripts->GetParams();
}

void Print(const char* format, ...)
{
    char text[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    g_resamp->GetConsole()->Print(text);
}

void CollectParams(CScript* pScript, int32 count)
{
    g_scripts->CollectParams(pScript, count);
}

void StoreParams(CScript* pScript, int32 count)
{
    g_scripts->StoreParams(pScript, count);
}

bool IsVariableType(uint8 type)
{
    switch (type)
    {
        case RESAMP_TYPE_GLOBAL:
        case RESAMP_TYPE_LOCAL:
        case RESAMP_TYPE_GLOBAL_ARRAY:
        case RESAMP_TYPE_LOCAL_ARRAY:
        case RESAMP_TYPE_GLOBAL_LABEL:
        case RESAMP_TYPE_LOCAL_LABEL:
        case RESAMP_TYPE_GLOBAL_LABEL_ARRAY:
        case RESAMP_TYPE_LOCAL_LABEL_ARRAY:
        case RESAMP_TYPE_GLOBAL_LABEL16:
        case RESAMP_TYPE_LOCAL_LABEL16:
        case RESAMP_TYPE_GLOBAL_LABEL16_ARRAY:
        case RESAMP_TYPE_LOCAL_LABEL16_ARRAY:
            return true;
    }
    return false;
}

bool IsNumberType(uint8 type)
{
    return type >= RESAMP_TYPE_INT32 && type <= RESAMP_TYPE_LOCAL_ARRAY;
}

static bool IsTextLabelVariableType(uint8 type)
{
    return type >= RESAMP_TYPE_GLOBAL_LABEL && type <= RESAMP_TYPE_LOCAL_LABEL_ARRAY;
}

static bool IsTextLabel16VariableType(uint8 type)
{
    return type >= RESAMP_TYPE_GLOBAL_LABEL16 && type <= RESAMP_TYPE_LOCAL_LABEL16_ARRAY;
}

uint8 GetArgType(CScript* pScript)
{
    return *pScript->pc;
}

int32 ReadInt(CScript* pScript)
{
    CollectParams(pScript, 1);
    return ScriptParams[0];
}

float ReadFloat(CScript* pScript)
{
    CollectParams(pScript, 1);
    return *(float*)&ScriptParams[0];
}

void WriteInt(CScript* pScript, int32 value)
{
    ScriptParams[0] = value;
    StoreParams(pScript, 1);
}

void WriteFloat(CScript* pScript, float value)
{
    *(float*)&ScriptParams[0] = value;
    StoreParams(pScript, 1);
}

void SetCondition(CScript* pScript, bool bResult)
{
    g_scripts->SetCondition(pScript, bResult);
}

void TellNotSupported(CScript* pScript)
{
    g_scripts->NotSupported(pScript, g_scripts->GetCommand());
}

void SkipArgs(CScript* pScript, int32 count)
{
    char buffer[MAX_STRING_ARG + 1];
    while (count-- > 0)
    {
        uint8 type = GetArgType(pScript);
        if (type == RESAMP_TYPE_END)
            return;
        if (IsNumberType(type))
            CollectParams(pScript, 1);
        else
            g_scripts->ReadText(pScript, buffer, MAX_STRING_ARG);
    }
}

void SkipUnusedArgs(CScript* pScript)
{
    while (GetArgType(pScript) != RESAMP_TYPE_END)
        SkipArgs(pScript, 1);
    pScript->pc++;
}

char* GetVariable(CScript* pScript, size_t* pSize)
{
    if (!IsVariableType(GetArgType(pScript)))
    {
        SkipArgs(pScript, 1);
        if (pSize)
            *pSize = 0;
        return NULL;
    }
    uint32 size = 0;
    char* pVariable = (char*)g_scripts->GetVariable(pScript, &size);
    if (pSize)
        *pSize = size;
    return pVariable;
}

const char* ReadStringArg(CScript* pScript, char* pBuffer, size_t size)
{
    static char s_aBuffers[4][MAX_STRING_ARG + 1];
    static int s_nBuffer;
    if (!pBuffer)
    {
        pBuffer = s_aBuffers[s_nBuffer];
        s_nBuffer = (s_nBuffer + 1) % 4;
        size = sizeof(s_aBuffers[0]);
    }
    if (size == 0)
        return NULL;
    memset(pBuffer, 0, size);

    uint8 type = GetArgType(pScript);
    if (type == RESAMP_TYPE_END)
        return NULL;
    if (IsNumberType(type))
    {
        // the string's address
        ReadMemoryString((uint32)ReadInt(pScript), pBuffer, size);
        return pBuffer;
    }
    if (type == RESAMP_TYPE_STRING)
    {
        // ReadTextLabelFromScript doesn't stop at the buffer's end
        pScript->pc++;
        uint8 length = *pScript->pc++;
        memcpy(pBuffer, pScript->pc, std::min((size_t)length, size - 1));
        pScript->pc += length;
        return pBuffer;
    }
    // a text label reads its 8 or 16 characters whatever the size, so it goes through a buffer that takes them
    char label[MAX_STRING_ARG + 1] = {};
    g_scripts->ReadText(pScript, label, MAX_STRING_ARG);
    StrCopy(pBuffer, size, label);
    return pBuffer;
}

void WriteStringArg(CScript* pScript, const char* pString)
{
    uint8 type = GetArgType(pScript);
    size_t length;
    if (IsTextLabelVariableType(type))
        length = SCRIPT_LABEL_LENGTH;
    else if (IsTextLabel16VariableType(type))
        length = SCRIPT_LABEL16_LENGTH;
    else if (IsNumberType(type))
    {
        size_t available;
        if (char* pDest = (char*)GetMemory((uint32)ReadInt(pScript), 1, &available, true))
            StrCopy(pDest, available, pString);
        return;
    }
    else
    {
        SkipArgs(pScript, 1);
        return;
    }
    char* pVariable = GetVariable(pScript, NULL);
    memset(pVariable, 0, length);
    strncpy(pVariable, pString, length - 1);
}

char* GetStringDestination(CScript* pScript, size_t* pSize)
{
    // a number (or a number variable) is the string's address
    if (IsNumberType(GetArgType(pScript)))
        return (char*)GetMemory((uint32)ReadInt(pScript), 1, pSize, true);
    return GetVariable(pScript, pSize);
}

static int Format(CScript* pScript, char* pOut, size_t size, const char* pFormat)
{
    size_t written = 0;
    const char* iter = pFormat;
    char buffer[MAX_STRING_ARG + 64];
    char spec[64];

    if (size == 0)
        return -1;
    while (*iter)
    {
        while (*iter && *iter != '%')
        {
            if (written + 1 >= size)
                return -1;
            pOut[written++] = *iter++;
        }
        if (*iter != '%')
            break;
        if (iter[1] == '%')
        {
            if (written + 1 >= size)
                return -1;
            pOut[written++] = '%';
            iter += 2;
            continue;
        }

        // flags and width
        char* pSpec = spec;
        char* pSpecEnd = spec + sizeof(spec) - 16;
        *pSpec++ = *iter++;
        while (*iter == '0' || *iter == '+' || *iter == '-' || *iter == ' ' || *iter == '*' || *iter == '#')
        {
            if (*iter == '*')
                pSpec += snprintf(pSpec, pSpecEnd - pSpec, "%d", ReadInt(pScript));
            else if (pSpec < pSpecEnd)
                *pSpec++ = *iter;
            iter++;
        }
        while (isdigit((uint8)*iter))
        {
            if (pSpec < pSpecEnd)
                *pSpec++ = *iter;
            iter++;
        }
        // precision
        if (*iter == '.')
        {
            *pSpec++ = *iter++;
            if (*iter == '*')
            {
                pSpec += snprintf(pSpec, pSpecEnd - pSpec, "%d", ReadInt(pScript));
                iter++;
            }
            else
            {
                while (isdigit((uint8)*iter))
                {
                    if (pSpec < pSpecEnd)
                        *pSpec++ = *iter;
                    iter++;
                }
            }
        }
        // the arguments are 32-bit whatever the size says, so it's dropped
        if (*iter == 'h' || *iter == 'l')
            iter++;
        if (*iter == '\0')
            break;

        const char* pText = buffer;
        switch (*iter)
        {
            case 's':
            {
                const char* pString = ReadStringArg(pScript);
                pText = pString ? pString : "(null)";
                break;
            }
            case 'c':
                buffer[0] = (char)ReadInt(pScript);
                buffer[1] = '\0';
                break;
            case 'p':
            case 'P':
                snprintf(buffer, sizeof(buffer), "%08X", (uint32)ReadInt(pScript));
                break;
            case 'a':
            case 'A':
            case 'e':
            case 'E':
            case 'f':
            case 'F':
            case 'g':
            case 'G':
                *pSpec++ = *iter;
                *pSpec = '\0';
                snprintf(buffer, sizeof(buffer), spec, (double)ReadFloat(pScript));
                break;
            default:
                *pSpec++ = *iter;
                *pSpec = '\0';
                snprintf(buffer, sizeof(buffer), spec, ReadInt(pScript));
                break;
        }
        iter++;
        while (*pText)
        {
            if (written + 1 >= size)
                return -1;
            pOut[written++] = *pText++;
        }
    }
    pOut[written] = '\0';
    return (int)written;
}

int FormatArgs(CScript* pScript, char* pOut, size_t size, const char* pFormat)
{
    int written = Format(pScript, pOut, size, pFormat);
    if (written < 0 && size > 0)
        pOut[size - 1] = '\0';
    return written;
}

uint8* GetMemory(uint32 address, size_t size, size_t* pAvailable, bool bWrite)
{
    uint8* pMemory = (uint8*)g_memory->GetPointer(address, (uint32)size, bWrite);
    if (pAvailable)
        *pAvailable = pMemory ? g_memory->GetSize(address) : 0;
    return pMemory;
}

void WriteMemory(uint32 address, int32 size, uint32 value)
{
    if (size <= 0)
        return;
    if (size <= 4)
        g_memory->Write(address, size, value);
    else if (uint8* pMemory = GetMemory(address, size, NULL, true))
        memset(pMemory, value & 0xFF, size);
    else
    {
        for (int32 i = 0; i < size; i++)
            g_memory->Write(address + i, 1, value & 0xFF);
    }
}

uint32 ReadMemory(uint32 address, int32 size)
{
    return size > 0 ? g_memory->Read(address, size) : 0;
}

bool ReadMemoryString(uint32 address, char* pBuffer, size_t size)
{
    if (size == 0)
        return false;
    pBuffer[0] = '\0';
    size_t available;
    const char* pText = (const char*)GetMemory(address, 1, &available);
    if (!pText)
        return false;
    StrCopyN(pBuffer, size, pText, available);
    return true;
}
