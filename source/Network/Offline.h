#pragma once

// the game without a server (no -c): the chat with commands to spawn things and set the world, and a teleport to the
// map's waypoint
void OfflineStartup();
// each step the network would run in
void OfflineProcess();
