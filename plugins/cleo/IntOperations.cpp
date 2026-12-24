// cleo's IntOperations plugin
#include "Cleo.h"

// x86's shifts take the count's low five bits, which the plugin's compiled shifts did
#define SHIFT_MASK 31

static int32 Mod(int32 a, int32 b)
{
    // a division by zero faulted the plugin
    if (b == 0 || (a == INT32_MIN && b == -1))
        return 0;
    return a % b;
}

// 0B10=3,%3d% = %1d% AND %2d%
static int8 CmdAnd(CScript* pScript)
{
    CollectParams(pScript, 2);
    WriteInt(pScript, ScriptParams[0] & ScriptParams[1]);
    return 0;
}

// 0B11=3,%3d% = %1d% OR %2d%
static int8 CmdOr(CScript* pScript)
{
    CollectParams(pScript, 2);
    WriteInt(pScript, ScriptParams[0] | ScriptParams[1]);
    return 0;
}

// 0B12=3,%3d% = %1d% XOR %2d%
static int8 CmdXor(CScript* pScript)
{
    CollectParams(pScript, 2);
    WriteInt(pScript, ScriptParams[0] ^ ScriptParams[1]);
    return 0;
}

// 0B13=2,%2d% = NOT %1d%
static int8 CmdNot(CScript* pScript)
{
    WriteInt(pScript, ~ReadInt(pScript));
    return 0;
}

// 0B14=3,%3d% = %1d% MOD %2d%
static int8 CmdMod(CScript* pScript)
{
    CollectParams(pScript, 2);
    WriteInt(pScript, Mod(ScriptParams[0], ScriptParams[1]));
    return 0;
}

// 0B15=3,%3d% = %1d% SHR %2d%
static int8 CmdShr(CScript* pScript)
{
    CollectParams(pScript, 2);
    WriteInt(pScript, ScriptParams[0] >> (ScriptParams[1] & SHIFT_MASK));
    return 0;
}

// 0B16=3,%3d% = %1d% SHL %2d%
static int8 CmdShl(CScript* pScript)
{
    CollectParams(pScript, 2);
    WriteInt(pScript, (int32)((uint32)ScriptParams[0] << (ScriptParams[1] & SHIFT_MASK)));
    return 0;
}

// the compound ones: the first argument is the variable, a literal there changes nothing

static int32* ReadOperand(CScript* pScript)
{
    return (int32*)GetVariable(pScript, NULL);
}

// 0B17=2,%1d% &= %2d%
static int8 CmdAndAssign(CScript* pScript)
{
    int32* pVariable = ReadOperand(pScript);
    int32 value = ReadInt(pScript);
    if (pVariable)
        *pVariable &= value;
    return 0;
}

// 0B18=2,%1d% |= %2d%
static int8 CmdOrAssign(CScript* pScript)
{
    int32* pVariable = ReadOperand(pScript);
    int32 value = ReadInt(pScript);
    if (pVariable)
        *pVariable |= value;
    return 0;
}

// 0B19=2,%1d% ^= %2d%
static int8 CmdXorAssign(CScript* pScript)
{
    int32* pVariable = ReadOperand(pScript);
    int32 value = ReadInt(pScript);
    if (pVariable)
        *pVariable ^= value;
    return 0;
}

// 0B1A=1,~%1d%
static int8 CmdNotAssign(CScript* pScript)
{
    int32* pVariable = ReadOperand(pScript);
    if (pVariable)
        *pVariable = ~*pVariable;
    return 0;
}

// 0B1B=2,%1d% %= %2d%
static int8 CmdModAssign(CScript* pScript)
{
    int32* pVariable = ReadOperand(pScript);
    int32 value = ReadInt(pScript);
    if (pVariable)
        *pVariable = Mod(*pVariable, value);
    return 0;
}

// 0B1C=2,%1d% >>= %2d%
static int8 CmdShrAssign(CScript* pScript)
{
    int32* pVariable = ReadOperand(pScript);
    int32 value = ReadInt(pScript);
    if (pVariable)
        *pVariable >>= value & SHIFT_MASK;
    return 0;
}

// 0B1D=2,%1d% <<= %2d%
static int8 CmdShlAssign(CScript* pScript)
{
    int32* pVariable = ReadOperand(pScript);
    int32 value = ReadInt(pScript);
    if (pVariable)
        *pVariable = (int32)((uint32)*pVariable << (value & SHIFT_MASK));
    return 0;
}

void RegisterIntOperationsCommands()
{
    g_scripts->RegisterCommand(0x0B10, CmdAnd, false);
    g_scripts->RegisterCommand(0x0B11, CmdOr, false);
    g_scripts->RegisterCommand(0x0B12, CmdXor, false);
    g_scripts->RegisterCommand(0x0B13, CmdNot, false);
    g_scripts->RegisterCommand(0x0B14, CmdMod, false);
    g_scripts->RegisterCommand(0x0B15, CmdShr, false);
    g_scripts->RegisterCommand(0x0B16, CmdShl, false);
    g_scripts->RegisterCommand(0x0B17, CmdAndAssign, false);
    g_scripts->RegisterCommand(0x0B18, CmdOrAssign, false);
    g_scripts->RegisterCommand(0x0B19, CmdXorAssign, false);
    g_scripts->RegisterCommand(0x0B1A, CmdNotAssign, false);
    g_scripts->RegisterCommand(0x0B1B, CmdModAssign, false);
    g_scripts->RegisterCommand(0x0B1C, CmdShrAssign, false);
    g_scripts->RegisterCommand(0x0B1D, CmdShlAssign, false);
}
