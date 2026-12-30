#pragma once

// sa-mp's internet audio streams (PlayAudioStreamForPlayer): downloaded with libcurl, played through the game's mixer

#include "../Core/Maths/Vector.h"

void AudioStreamPlay(const char* szURL, const CVector& vecPos, float fRadius, bool bUsePos);
void AudioStreamStop(bool bWait = true);            // also called on disconnect and gmx, which wait for the worker; StopAudioStream doesn't
void AudioStreamProcess();
void AudioStreamDraw();            // the song and the station at the bottom left, once the stream gave both

// a url decoded on its own thread, for cleo's audio streams: interleaved f32 pcm taken on the game's thread
class CNetAudioSource;
CNetAudioSource* NetAudioSourceOpen(const char* szURL);
void NetAudioSourceClose(CNetAudioSource* pSource);
// up to numFrames (of at most 8 channels) in one format, 0 while less than that is decoded and the stream goes on
uint32 NetAudioSourceRead(CNetAudioSource* pSource, float* pOut, uint32 numFrames, uint32& channels, uint32& sampleRate);
bool NetAudioSourceEnded(CNetAudioSource* pSource);            // failed or ended, and all its pcm read
