// port of junior_djjr's realskybox, reads the mod's own files from realskybox/
#pragma once

// the files are there (disk or mod) and didn't fail to load
bool IsRealSkyboxAvailable();
bool IsRealSkyboxEnabled();
// after the sky and the moon, main camera only
void RealSkyboxRender();
void RealSkyboxShutdown();
