#pragma once

// the graphics settings window of the imgui menu: CExtraSettings's settings in groups, each changed at once and saved
// to extrasettings.ini
class CGraphicsMenu
{
public:
    // inside the imgui frame; *pbOpen goes false when its close button is clicked
    static void Draw(bool* pbOpen);
};
