// maths, the scripts' memory and the strings in it
#include "SampFuncs.h"

#include <Core/_stl_extensions.h>

#include <algorithm>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

// math

// 0C00=2,%2d% = abs %1d%
static int8 CmdAbs(CScript* pScript)
{
    WriteFloat(pScript, fabsf(ReadFloat(pScript)));
    return 0;
}

// 0C01-0C0B: one float in, one out
static int8 CmdMathFunction(CScript* pScript)
{
    float value = ReadFloat(pScript);
    float result = 0.0f;
    switch (g_scripts->GetCommand())
    {
        case 0x0C01:
            result = value * 57.29578f;
            break;
        case 0x0C02:
            result = value * 0.017453294f;
            break;
        case 0x0C03:
            result = sinf(value);
            break;
        case 0x0C04:
            result = asinf(value);
            break;
        case 0x0C05:
            result = cosf(value);
            break;
        case 0x0C06:
            result = acosf(value);
            break;
        case 0x0C07:
            result = tanf(value);
            break;
        case 0x0C08:
            result = atanf(value);
            break;
        case 0x0C0A:
            result = ceilf(value);
            break;
        case 0x0C0B:
            result = floorf(value);
            break;
    }
    WriteFloat(pScript, result);
    return 0;
}

// 0C09=3,%3d% = pow %1d% %2d%
static int8 CmdPow(CScript* pScript)
{
    float base = ReadFloat(pScript);
    float exponent = ReadFloat(pScript);
    WriteFloat(pScript, powf(base, exponent));
    return 0;
}

// a rotation matrix's rows to a quaternion, w first
static void MatrixToQuat(const float m[9], float q[4])
{
    q[0] = sqrtf(std::max(0.0f, 1.0f + m[0] + m[4] + m[8])) * 0.5f;
    q[1] = copysignf(sqrtf(std::max(0.0f, 1.0f + m[0] - m[4] - m[8])) * 0.5f, m[7] - m[5]);
    q[2] = copysignf(sqrtf(std::max(0.0f, 1.0f - m[0] + m[4] - m[8])) * 0.5f, m[2] - m[6]);
    q[3] = copysignf(sqrtf(std::max(0.0f, 1.0f - m[0] - m[4] + m[8])) * 0.5f, m[3] - m[1]);
}

static void QuatToMatrix(const float q[4], float m[9])
{
    float w = q[0], x = q[1], y = q[2], z = q[3];
    m[0] = w * w + x * x - y * y - z * z;
    m[1] = 2.0f * (x * y - w * z);
    m[2] = 2.0f * (w * y + x * z);
    m[3] = 2.0f * (x * y + w * z);
    m[4] = w * w - x * x + y * y - z * z;
    m[5] = 2.0f * (y * z - w * x);
    m[6] = 2.0f * (x * z - w * y);
    m[7] = 2.0f * (y * z + w * x);
    m[8] = w * w - x * x - y * y + z * z;
}

// gta's CMatrix: right, forward and up, each padded to 16 bytes
#define MATRIX_SIZE 0x2C

// 0C30=2,matrix %1d% to_quat %2d%
static int8 CmdMatrixToQuat(CScript* pScript)
{
    uint32 matrix = (uint32)ReadInt(pScript);
    uint32 quat = (uint32)ReadInt(pScript);
    const float* pMatrix = (const float*)GetMemory(matrix, MATRIX_SIZE);
    float* pQuat = (float*)GetMemory(quat, 4 * sizeof(float), NULL, true);
    if (pMatrix && pQuat)
    {
        float m[9];
        for (int32 row = 0; row < 3; row++)
            memcpy(&m[row * 3], &pMatrix[row * 4], 3 * sizeof(float));
        float q[4];
        MatrixToQuat(m, q);
        memcpy(pQuat, q, sizeof(q));
    }
    return 0;
}

// 0C31=2,quat %1d% to_matrix %2d%
static int8 CmdQuatToMatrix(CScript* pScript)
{
    uint32 quat = (uint32)ReadInt(pScript);
    uint32 matrix = (uint32)ReadInt(pScript);
    const float* pQuat = (const float*)GetMemory(quat, 4 * sizeof(float));
    float* pMatrix = (float*)GetMemory(matrix, MATRIX_SIZE, NULL, true);
    if (pQuat && pMatrix)
    {
        float q[4], m[9];
        memcpy(q, pQuat, sizeof(q));
        QuatToMatrix(q, m);
        for (int32 row = 0; row < 3; row++)
            memcpy(&pMatrix[row * 4], &m[row * 3], 3 * sizeof(float));
    }
    return 0;
}

// 0C32=13,axes %1d% %2d% %3d% %4d% %5d% %6d% %7d% %8d% %9d% to_quat %10d% %11d% %12d% %13d%
static int8 CmdAxesToQuat(CScript* pScript)
{
    float m[9], q[4];
    for (float& value : m)
        value = ReadFloat(pScript);
    MatrixToQuat(m, q);
    for (float value : q)
        WriteFloat(pScript, value);
    return 0;
}

// 0C33=13,quat %1d% %2d% %3d% %4d% to_axes %5d% %6d% %7d% %8d% %9d% %10d% %11d% %12d% %13d%
static int8 CmdQuatToAxes(CScript* pScript)
{
    float q[4], m[9];
    for (float& value : q)
        value = ReadFloat(pScript);
    QuatToMatrix(q, m);
    for (float value : m)
        WriteFloat(pScript, value);
    return 0;
}

// memory

// 0C0C=4,%4d% = read_memory %1d% offset %2d% size %3d%
static int8 CmdReadMemoryWithOffset(CScript* pScript)
{
    uint32 address = (uint32)ReadInt(pScript);
    address += (uint32)ReadInt(pScript);
    int32 size = ReadInt(pScript);
    bool bResult = size >= 1 && size <= 4 && GetMemory(address, size);
    WriteInt(pScript, bResult ? (int32)ReadMemory(address, size) : 0);
    SetCondition(pScript, bResult);
    return 0;
}

// 0C0D=4,write_memory %1d% offset %2d% size %3d% value %4d%
static int8 CmdWriteMemoryWithOffset(CScript* pScript)
{
    uint32 address = (uint32)ReadInt(pScript);
    address += (uint32)ReadInt(pScript);
    int32 size = ReadInt(pScript);
    uint32 value = (uint32)ReadInt(pScript);
    bool bResult = size >= 1 && size <= 4 && GetMemory(address, size, NULL, true);
    if (bResult)
        WriteMemory(address, size, value);
    SetCondition(pScript, bResult);
    return 0;
}

// 0C0E=3,%3d% = array %1d% element %2d% (4 bytes) / 0C1D=4 with the element size
static int8 CmdReadArrayElement(CScript* pScript)
{
    uint32 address = (uint32)ReadInt(pScript);
    uint32 index = (uint32)ReadInt(pScript);
    int32 size = g_scripts->GetCommand() == 0x0C1D ? ReadInt(pScript) : 4;
    address += index * (uint32)size;
    bool bResult = size >= 1 && size <= 4 && GetMemory(address, size);
    WriteInt(pScript, bResult ? (int32)ReadMemory(address, size) : 0);
    SetCondition(pScript, bResult);
    return 0;
}

// 0C0F=3,array %1d% element %2d% (4 bytes) = %3d% / 0C1E=4 with the element size
static int8 CmdWriteArrayElement(CScript* pScript)
{
    uint32 address = (uint32)ReadInt(pScript);
    uint32 index = (uint32)ReadInt(pScript);
    int32 size = g_scripts->GetCommand() == 0x0C1E ? ReadInt(pScript) : 4;
    uint32 value = (uint32)ReadInt(pScript);
    address += index * (uint32)size;
    bool bResult = size >= 1 && size <= 4 && GetMemory(address, size, NULL, true);
    if (bResult)
        WriteMemory(address, size, value);
    SetCondition(pScript, bResult);
    return 0;
}

static bool CopyMemory(uint32 dest, uint32 src, size_t size)
{
    uint8* pDest = GetMemory(dest, size, NULL, true);
    const uint8* pSrc = GetMemory(src, size);
    if (pDest && pSrc)
    {
        memmove(pDest, pSrc, size);
        return true;
    }
    // across blocks or through a struct, a byte at a time
    std::vector<uint8> bytes(size);
    for (size_t i = 0; i < size; i++)
        bytes[i] = (uint8)ReadMemory(src + (uint32)i, 1);
    for (size_t i = 0; i < size; i++)
        WriteMemory(dest + (uint32)i, 1, bytes[i]);
    return true;
}

// 0C10=3,memcpy destination %1d% source %2d% size %3d%
static int8 CmdMemCopy(CScript* pScript)
{
    uint32 dest = (uint32)ReadInt(pScript);
    uint32 src = (uint32)ReadInt(pScript);
    int32 size = ReadInt(pScript);
    SetCondition(pScript, dest && src && size > 0 && CopyMemory(dest, src, size));
    return 0;
}

// 0C11=3,memset destination %1d% value %2d% size %3d%
static int8 CmdMemFill(CScript* pScript)
{
    uint32 dest = (uint32)ReadInt(pScript);
    int32 value = ReadInt(pScript);
    int32 size = ReadInt(pScript);
    uint8* p = dest && size > 0 ? GetMemory(dest, size, NULL, true) : NULL;
    if (p)
        memset(p, value, size);
    SetCondition(pScript, p != NULL);
    return 0;
}

// 0C12=3,memcmp %1d% %2d% size %3d%
static int8 CmdMemCompare(CScript* pScript)
{
    uint32 a = (uint32)ReadInt(pScript);
    uint32 b = (uint32)ReadInt(pScript);
    int32 size = ReadInt(pScript);
    const uint8* pA = a && size > 0 ? GetMemory(a, size) : NULL;
    const uint8* pB = b && size > 0 ? GetMemory(b, size) : NULL;
    SetCondition(pScript, pA && pB && memcmp(pA, pB, size) == 0);
    return 0;
}

// 0C1F=4,%4d% = buffer %1d% element %2d% size %3d% pointer
static int8 CmdGetElementPointer(CScript* pScript)
{
    uint32 address = (uint32)ReadInt(pScript);
    uint32 index = (uint32)ReadInt(pScript);
    uint32 size = (uint32)ReadInt(pScript);
    WriteInt(pScript, (int32)(address + index * size));
    return 0;
}

// strings

// 0C20=4,buffer %1d% element %2d% size %3d% = string %4d%
static int8 CmdWriteStringToElement(CScript* pScript)
{
    uint32 address = (uint32)ReadInt(pScript);
    uint32 index = (uint32)ReadInt(pScript);
    uint32 size = (uint32)ReadInt(pScript);
    tStringArg src;
    ReadPointerArg(pScript, &src);
    size_t available;
    char* pDest = size ? (char*)GetMemory(address + index * size, 1, &available, true) : NULL;
    if (pDest)
        strncpy(pDest, src.p, std::min((size_t)size, available));
    return 0;
}

// 0C13=2,strcpy destination %1d% source %2d%
static int8 CmdStrCopy(CScript* pScript)
{
    size_t available;
    char* pDest = ReadDestination(pScript, &available);
    tStringArg src;
    ReadPointerArg(pScript, &src);
    if (pDest)
        memmove(pDest, src.p, std::min(strlen(src.p) + 1, available));
    return 0;
}

// 0C24=3,strncpy destination %1d% source %2d% size %3d%
static int8 CmdStrNCopy(CScript* pScript)
{
    size_t available;
    char* pDest = ReadDestination(pScript, &available);
    tStringArg src;
    ReadPointerArg(pScript, &src);
    int32 count = ReadInt(pScript);
    if (pDest && count >= 0 && (size_t)count < available)
    {
        strncpy(pDest, src.p, count);
        pDest[count] = '\0';
    }
    return 0;
}

// 0C15=2,strcat destination %1d% source %2d% / 0C27=3 up to a count
static int8 CmdStrCat(CScript* pScript)
{
    size_t available;
    char* pDest = ReadDestination(pScript, &available);
    tStringArg src;
    ReadPointerArg(pScript, &src);
    size_t count = strlen(src.p);
    if (g_scripts->GetCommand() == 0x0C27)
    {
        int32 limit = ReadInt(pScript);
        count = std::min(count, (size_t)std::max(limit, 0));
    }
    if (pDest)
    {
        const char* pEnd = (const char*)memchr(pDest, 0, available);
        if (pEnd)
        {
            size_t length = pEnd - pDest;
            count = std::min(count, available - length - 1);
            memmove(pDest + length, src.p, count);
            pDest[length + count] = '\0';
        }
    }
    return 0;
}

// 0C14=2,strcmp %1d% %2d% / 0C21 ignoring case
static int8 CmdStrEqual(CScript* pScript)
{
    tStringArg a, b;
    ReadPointerArg(pScript, &a);
    ReadPointerArg(pScript, &b);
    bool bIgnoreCase = g_scripts->GetCommand() == 0x0C21;
    SetCondition(pScript, (bIgnoreCase ? StrICmp(a.p, b.p) : strcmp(a.p, b.p)) == 0);
    return 0;
}

// 0C25=3,strncmp %1d% %2d% %3d%
static int8 CmdStrNEqual(CScript* pScript)
{
    tStringArg a, b;
    ReadPointerArg(pScript, &a);
    ReadPointerArg(pScript, &b);
    int32 count = ReadInt(pScript);
    SetCondition(pScript, strncmp(a.p, b.p, std::max(count, 0)) == 0);
    return 0;
}

// strtok's place: an address, the next call goes on from it
static uint32 s_nTokenAddress;
static char s_szTokenCopy[MAX_TEXT];
static uint32 s_nTokenCopyAddress;

// 0C16=3,%3d% = strtok %1d% delimiter %2d%
static int8 CmdStrTok(CScript* pScript)
{
    // a number is the string's address, 0 the last one's rest; a literal is tokenised in a copy
    uint32 address;
    if (IsNumberType(GetArgType(pScript)))
    {
        address = (uint32)ReadInt(pScript);
        if (!address)
            address = s_nTokenAddress;
    }
    else
    {
        if (!s_nTokenCopyAddress)
            s_nTokenCopyAddress = g_memory->Map(s_szTokenCopy, sizeof(s_szTokenCopy), true);
        ReadStringArg(pScript, s_szTokenCopy, sizeof(s_szTokenCopy));
        address = s_nTokenCopyAddress;
    }
    tStringArg delimiters;
    ReadPointerArg(pScript, &delimiters);

    uint32 token = 0;
    size_t available;
    char* p = address ? (char*)GetMemory(address, 1, &available, true) : NULL;
    s_nTokenAddress = 0;
    if (p && memchr(p, 0, available))
    {
        size_t skip = strspn(p, delimiters.p);
        if (p[skip])
        {
            token = address + (uint32)skip;
            size_t length = strcspn(p + skip, delimiters.p);
            if (p[skip + length])
            {
                p[skip + length] = '\0';
                s_nTokenAddress = token + (uint32)length + 1;
            }
        }
    }
    WriteInt(pScript, (int32)token);
    SetCondition(pScript, token != 0);
    return 0;
}

// 0C17=2,%2d% = strlen %1d%
static int8 CmdStrLen(CScript* pScript)
{
    tStringArg str;
    ReadPointerArg(pScript, &str);
    WriteInt(pScript, (int32)strlen(str.p));
    return 0;
}

static const char* StrIStr(const char* pText, const char* pFind)
{
    size_t length = strlen(pFind);
    for (const char* p = pText; *p; p++)
    {
        if (StrNICmp(p, pFind, length) == 0)
            return p;
    }
    return length ? NULL : pText;
}

// 0C18=3,%3d% = strstr %1d% %2d% / 0C29 ignoring case, 0C2B strpbrk
static int8 CmdStrSearch(CScript* pScript)
{
    tStringArg str, find;
    ReadPointerArg(pScript, &str);
    ReadPointerArg(pScript, &find);
    const char* p;
    if (g_scripts->GetCommand() == 0x0C29)
        p = StrIStr(str.p, find.p);
    else if (g_scripts->GetCommand() == 0x0C2B)
        p = strpbrk(str.p, find.p);
    else
        p = strstr(str.p, find.p);
    uint32 result = StringArgPointer(str, p);
    WriteInt(pScript, (int32)result);
    SetCondition(pScript, result != 0);
    return 0;
}

// 0C2A=3,%3d% = strchr %1d% char %2d% / 0C2C strrchr
static int8 CmdStrChr(CScript* pScript)
{
    tStringArg str;
    ReadPointerArg(pScript, &str);
    char c = (char)ReadInt(pScript);
    const char* p = g_scripts->GetCommand() == 0x0C2C ? strrchr(str.p, c) : strchr(str.p, c);
    uint32 result = StringArgPointer(str, p);
    WriteInt(pScript, (int32)result);
    SetCondition(pScript, result != 0);
    return 0;
}

// 0C19=3,%3d% = strcspn %1d% %2d% / 0C2E strspn
static int8 CmdStrSpan(CScript* pScript)
{
    tStringArg str, set;
    ReadPointerArg(pScript, &str);
    ReadPointerArg(pScript, &set);
    size_t span = g_scripts->GetCommand() == 0x0C2E ? strspn(str.p, set.p) : strcspn(str.p, set.p);
    WriteInt(pScript, (int32)span);
    SetCondition(pScript, span != 0);
    return 0;
}

// 0C1A=2,%2d% = atoi %1d%
static int8 CmdAtoi(CScript* pScript)
{
    tStringArg str;
    ReadPointerArg(pScript, &str);
    WriteInt(pScript, atoi(str.p));
    return 0;
}

// 0C1B=2,%2d% = atof %1d%
static int8 CmdAtof(CScript* pScript)
{
    tStringArg str;
    ReadPointerArg(pScript, &str);
    WriteFloat(pScript, (float)atof(str.p));
    return 0;
}

// 0C1C=3,%3d% = itoa %1d% radix %2d%
static int8 CmdItoa(CScript* pScript)
{
    int32 value = ReadInt(pScript);
    int32 radix = ReadInt(pScript);
    char buffer[40] = {};
    if (radix >= 2 && radix <= 36)
    {
        // _ltoa: signed in base 10, the bits in the others
        bool bNegative = radix == 10 && value < 0;
        uint32 number = bNegative ? 0u - (uint32)value : (uint32)value;
        char digits[40];
        int32 count = 0;
        do
        {
            uint32 digit = number % radix;
            digits[count++] = (char)(digit < 10 ? '0' + digit : 'a' + digit - 10);
            number /= radix;
        }
        while (number);
        int32 length = 0;
        if (bNegative)
            buffer[length++] = '-';
        while (count)
            buffer[length++] = digits[--count];
    }
    WriteStringArg(pScript, buffer);
    return 0;
}

// 0C26=2,%2d% = strupr %1d% / 0C28 strlwr, 0C2D strrev
static int8 CmdStrTransform(CScript* pScript)
{
    tStringArg str;
    ReadPointerArg(pScript, &str);
    std::string text = str.p;
    if (g_scripts->GetCommand() == 0x0C26)
        text = ToUpper(text);
    else if (g_scripts->GetCommand() == 0x0C28)
        text = ToLower(text);
    else
        std::reverse(text.begin(), text.end());
    WriteStringArg(pScript, text.c_str());
    return 0;
}

// 0C2F=4,%4d% = strtol %1d% radix %2d% end %3d%
static int8 CmdStrToL(CScript* pScript)
{
    tStringArg str;
    ReadPointerArg(pScript, &str);
    int32 radix = ReadInt(pScript);
    char* pEnd = NULL;
    uint32 value = (uint32)strtoul(str.p, &pEnd, radix);
    uint8 type = GetArgType(pScript);
    if (type == RESAMP_TYPE_INT32 || type == RESAMP_TYPE_INT8 || type == RESAMP_TYPE_INT16)
        SkipArgs(pScript, 1);
    else
        WriteInt(pScript, (int32)StringArgPointer(str, pEnd));
    WriteInt(pScript, (int32)value);
    return 0;
}

// 0C22=3,bin %1d% to_hex %2d% size %3d%
static int8 CmdBinToHex(CScript* pScript)
{
    uint32 src = (uint32)ReadInt(pScript);
    size_t available;
    char* pDest = ReadDestination(pScript, &available);
    int32 size = ReadInt(pScript);
    const uint8* pSrc = src && size > 0 ? GetMemory(src, size) : NULL;
    bool bResult = pSrc && pDest && available > (size_t)size * 2;
    if (bResult)
    {
        for (int32 i = 0; i < size; i++)
            snprintf(pDest + i * 2, 3, "%02X", pSrc[i]);
    }
    SetCondition(pScript, bResult);
    return 0;
}

static int32 HexDigit(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

// 0C23=3,hex %1d% to_bin %2d% size %3d%
static int8 CmdHexToBin(CScript* pScript)
{
    tStringArg str;
    ReadPointerArg(pScript, &str);
    uint32 dest = (uint32)ReadInt(pScript);
    int32 maxSize = ReadInt(pScript);
    size_t count = strlen(str.p) / 2;
    uint8* pDest = dest && count && count <= (size_t)std::max(maxSize, 0) ? GetMemory(dest, count, NULL, true) : NULL;
    if (pDest)
    {
        for (size_t i = 0; i < count; i++)
        {
            int32 high = HexDigit(str.p[i * 2]);
            int32 low = HexDigit(str.p[i * 2 + 1]);
            pDest[i] = (uint8)((high < 0 ? 0 : high) << 4 | (low < 0 ? 0 : low));
        }
    }
    SetCondition(pScript, pDest != NULL);
    return 0;
}

// 0C3A=-1,%1d% = string_pointer %2d% (the rest skipped)
static int8 CmdStringPointer(CScript* pScript)
{
    // the output first, written after the string's place is known
    uint8* pOutput = pScript->pc;
    SkipArgs(pScript, 1);
    uint8 type = GetArgType(pScript);
    uint32 address = 0;
    if (type == RESAMP_TYPE_LABEL || type == RESAMP_TYPE_LABEL16 || type == RESAMP_TYPE_STRING)
    {
        address = g_memory->GetAddress(pScript->pc + (type == RESAMP_TYPE_STRING ? 2 : 1));
        SkipArgs(pScript, 1);
    }
    else if (IsTextLabelVariable(type))
    {
        // the script's locals are mapped with its struct
        g_memory->GetScriptAddress(pScript);
        char* pVariable = GetVariable(pScript, NULL);
        address = pVariable ? g_memory->GetAddress(pVariable) : 0;
    }
    else
        address = (uint32)ReadInt(pScript);
    uint8* pRest = pScript->pc;
    pScript->pc = pOutput;
    WriteInt(pScript, (int32)address);
    pScript->pc = pRest;
    SkipUnusedArgs(pScript);
    return 0;
}

// environment and text

static std::string Utf16ToUtf8(const std::u16string& text)
{
    std::string out;
    for (size_t i = 0; i < text.size(); i++)
    {
        uint32 c = text[i];
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < text.size() && text[i + 1] >= 0xDC00 && text[i + 1] < 0xE000)
            c = 0x10000 + ((c - 0xD800) << 10) + (text[++i] - 0xDC00);
        if (c < 0x80)
            out += (char)c;
        else if (c < 0x800)
        {
            out += (char)(0xC0 | c >> 6);
            out += (char)(0x80 | (c & 0x3F));
        }
        else if (c < 0x10000)
        {
            out += (char)(0xE0 | c >> 12);
            out += (char)(0x80 | (c >> 6 & 0x3F));
            out += (char)(0x80 | (c & 0x3F));
        }
        else
        {
            out += (char)(0xF0 | c >> 18);
            out += (char)(0x80 | (c >> 12 & 0x3F));
            out += (char)(0x80 | (c >> 6 & 0x3F));
            out += (char)(0x80 | (c & 0x3F));
        }
    }
    return out;
}

static std::u16string Utf8ToUtf16(const std::string& text)
{
    std::u16string out;
    for (size_t i = 0; i < text.size();)
    {
        uint8 lead = (uint8)text[i++];
        int32 more = lead >= 0xF0 ? 3 : lead >= 0xE0 ? 2 : lead >= 0xC0 ? 1 : 0;
        uint32 c = more ? lead & (0x3F >> more) : lead;
        for (; more && i < text.size(); more--)
            c = c << 6 | ((uint8)text[i++] & 0x3F);
        if (c >= 0x10000)
        {
            out += (char16_t)(0xD800 + ((c - 0x10000) >> 10));
            out += (char16_t)(0xDC00 + ((c - 0x10000) & 0x3FF));
        }
        else
            out += (char16_t)c;
    }
    return out;
}

// utf-8, empty if there's none
static std::string GetEnvironment(const std::string& name)
{
#ifdef PLATFORM_WINDOWS
    const wchar_t* pValue = _wgetenv((const wchar_t*)Utf8ToUtf16(name).c_str());
    return pValue ? Utf16ToUtf8((const char16_t*)pValue) : "";
#else
    const char* pValue = getenv(name.c_str());
    return pValue ? pValue : "";
#endif
}

// 0C67=3,get_environment_variable %1d% to %2d% size %3d%
static int8 CmdGetEnvironmentVariable(CScript* pScript)
{
    std::string name = ToUtf8(ReadString(pScript).c_str());
    uint32 dest = (uint32)ReadInt(pScript);
    int32 size = ReadInt(pScript);
    std::string value = GetEnvironment(name);
    size_t available;
    char* pDest = dest && size > 0 ? (char*)GetMemory(dest, 1, &available, true) : NULL;
    bool bResult = !value.empty() && pDest;
    if (bResult)
        StrCopy(pDest, std::min((size_t)size, available), FromUtf8(value.c_str()).c_str());
    SetCondition(pScript, bResult);
    return 0;
}

// 0C68=3,unicode_string %1d% to_ansi %2d% size %3d%
static int8 CmdUnicodeToAnsi(CScript* pScript)
{
    uint32 src = (uint32)ReadInt(pScript);
    uint32 dest = (uint32)ReadInt(pScript);
    int32 size = ReadInt(pScript);
    size_t srcAvailable = 0, destAvailable = 0;
    const uint8* pSrc = src ? GetMemory(src, 2, &srcAvailable) : NULL;
    char* pDest = dest && size > 0 ? (char*)GetMemory(dest, 1, &destAvailable, true) : NULL;
    bool bResult = pSrc && pDest;
    if (bResult)
    {
        std::u16string text;
        for (size_t i = 0; i + 1 < srcAvailable && (pSrc[i] || pSrc[i + 1]); i += 2)
            text += (char16_t)(pSrc[i] | pSrc[i + 1] << 8);
        StrCopy(pDest, std::min((size_t)size, destAvailable), FromUtf8(Utf16ToUtf8(text).c_str()).c_str());
    }
    SetCondition(pScript, bResult);
    return 0;
}

// 0C69=3,ansi_string %1d% to_unicode %2d% size %3d%
static int8 CmdAnsiToUnicode(CScript* pScript)
{
    tStringArg str;
    ReadPointerArg(pScript, &str);
    uint32 dest = (uint32)ReadInt(pScript);
    int32 count = ReadInt(pScript);
    size_t available = 0;
    uint8* pDest = dest && count > 0 ? GetMemory(dest, 2, &available, true) : NULL;
    bool bResult = false;
    if (pDest)
    {
        // whole or not at all, with the terminator, as MultiByteToWideChar's
        std::u16string text = Utf8ToUtf16(ToUtf8(str.p));
        size_t room = std::min((size_t)count, available / 2);
        bResult = text.size() < room;
        if (bResult)
            memcpy(pDest, text.c_str(), (text.size() + 1) * sizeof(char16_t));
        else
            pDest[0] = pDest[1] = 0;
    }
    SetCondition(pScript, bResult);
    return 0;
}

void RegisterMemoryCommands()
{
    static const tCommand s_aCommands[] = {
        {0x0C00, CmdAbs},
        {0x0C01, CmdMathFunction},
        {0x0C02, CmdMathFunction},
        {0x0C03, CmdMathFunction},
        {0x0C04, CmdMathFunction},
        {0x0C05, CmdMathFunction},
        {0x0C06, CmdMathFunction},
        {0x0C07, CmdMathFunction},
        {0x0C08, CmdMathFunction},
        {0x0C09, CmdPow},
        {0x0C0A, CmdMathFunction},
        {0x0C0B, CmdMathFunction},
        {0x0C0C, CmdReadMemoryWithOffset},
        {0x0C0D, CmdWriteMemoryWithOffset},
        {0x0C0E, CmdReadArrayElement},
        {0x0C0F, CmdWriteArrayElement},
        {0x0C10, CmdMemCopy},
        {0x0C11, CmdMemFill},
        {0x0C12, CmdMemCompare},
        {0x0C13, CmdStrCopy},
        {0x0C14, CmdStrEqual},
        {0x0C15, CmdStrCat},
        {0x0C16, CmdStrTok},
        {0x0C17, CmdStrLen},
        {0x0C18, CmdStrSearch},
        {0x0C19, CmdStrSpan},
        {0x0C1A, CmdAtoi},
        {0x0C1B, CmdAtof},
        {0x0C1C, CmdItoa},
        {0x0C1D, CmdReadArrayElement},
        {0x0C1E, CmdWriteArrayElement},
        {0x0C1F, CmdGetElementPointer},
        {0x0C20, CmdWriteStringToElement},
        {0x0C21, CmdStrEqual},
        {0x0C22, CmdBinToHex},
        {0x0C23, CmdHexToBin},
        {0x0C24, CmdStrNCopy},
        {0x0C25, CmdStrNEqual},
        {0x0C26, CmdStrTransform},
        {0x0C27, CmdStrCat},
        {0x0C28, CmdStrTransform},
        {0x0C29, CmdStrSearch},
        {0x0C2A, CmdStrChr},
        {0x0C2B, CmdStrSearch},
        {0x0C2C, CmdStrChr},
        {0x0C2D, CmdStrTransform},
        {0x0C2E, CmdStrSpan},
        {0x0C2F, CmdStrToL},
        {0x0C30, CmdMatrixToQuat},
        {0x0C31, CmdQuatToMatrix},
        {0x0C32, CmdAxesToQuat},
        {0x0C33, CmdQuatToAxes},
        {0x0C3A, CmdStringPointer},
        {0x0C67, CmdGetEnvironmentVariable},
        {0x0C68, CmdUnicodeToAnsi},
        {0x0C69, CmdAnsiToUnicode},
    };
    RegisterCommands(s_aCommands);
}

void MemoryStop()
{
    if (s_nTokenCopyAddress)
        g_memory->Unmap(s_nTokenCopyAddress);
    s_nTokenCopyAddress = 0;
    s_nTokenAddress = 0;
}
