#pragma once

// sampfuncs' console commands for scripting: op (and a line that starts with an opcode), printv, prints, getresult,
// threads and run
class CScriptConsole
{
public:
    static void Init();
    static void Process();            // runs the lines typed since the last call, at the scripts' time in the frame
};
