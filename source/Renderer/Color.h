#pragma once

#include "../Core/_types.h"

class CRGBA : public rw::RGBA
{
public:
    CRGBA() {}
    CRGBA(uint8 r, uint8 g, uint8 b, uint8 a)
    {
        red = r;
        green = g;
        blue = b;
        alpha = a;
    }
    ~CRGBA() {}
    CRGBA& operator=(const CRGBA& r)
    {
        red = r.red;
        green = r.green;
        blue = r.blue;
        alpha = r.alpha;
        return *this;
    }
};
