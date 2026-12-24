#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"

// SetPlayerCheckpoint / SetPlayerRaceCheckpoint state, drawn every frame
void CheckpointsSetNormal(const CVector& vecPos, float fSize);
void CheckpointsDisableNormal();
void CheckpointsSetRace(unsigned char byteType, const CVector& vecPos, const CVector& vecNext, float fSize);
void CheckpointsDisableRace();

void CheckpointsProcess();
void CheckpointsReset();
