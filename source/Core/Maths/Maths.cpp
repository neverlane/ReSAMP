#include "Maths.h"

float CMaths::ms_SinTable[SIN_TABLE_SIZE];

void CMaths::InitMathsTables()
{
    for (int32 i = 0; i < SIN_TABLE_SIZE; i++)
        ms_SinTable[i] = Sin(i * (TWOPI / SIN_TABLE_SIZE));
}
