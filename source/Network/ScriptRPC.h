#pragma once

class RakClientInterface;

// rpcs driven by server script natives (SetPlayerPos, CreateObject, ...)
void RegisterScriptRPCs(RakClientInterface* pRakClient);
void UnRegisterScriptRPCs(RakClientInterface* pRakClient);
