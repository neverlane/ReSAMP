#pragma once

// sa-mp's packed animation ids (1-based index into its anim name table), the CPed methods are declared in
// Ped.h

class CPed;

#define NUM_SAMP_ANIMATIONS 1812

uint16 FindAnimation(const char* szLibrary, const char* szName);            // 1-based id of "LIB:NAME", 0xffff when unknown
const char* GetAnimationName(short sIndex);                                 // "LIB:NAME" for a 1-based id, null when out of range

// AddAnimation/BlendAnimation by group and id: the local ped's last queued anim, packed by sa-mp when no named
// anim task runs; fDelta < 0 keeps the last blend
void PedAnimationQueued(rw::Clump* pClump, int iGroup, int iAnim, float fDelta);
