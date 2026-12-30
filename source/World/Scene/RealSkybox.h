// port of junior_djjr's realskybox, reads the mod's own files from realskybox/
#pragma once

bool IsRealSkyboxAvailable();            // the files are there (disk or mod) and didn't fail to load
bool IsRealSkyboxEnabled();
void RealSkyboxRender();            // after the sky and the moon, main camera only
void RealSkyboxShutdown();
