// Euler angles in any order, after Ken Shoemake's "Euler Angle Conversion" (Graphics Gems IV).
#include "Matrix.h"

#include <float.h>

#define EulFrmS 0
#define EulFrmR 1
#define EulRepNo 0
#define EulRepYes 1
#define EulParEven 0
#define EulParOdd 1
#define EulSafe "\000\001\002\000"
#define EulNext "\001\002\000\001"
// unpack an order: inner axis i, parity n, repetition s, frame f, and the other axes j, k (and h)
#define EulGetOrd(ord, i, j, k, h, n, s, f)                                                                                                                                        \
    {                                                                                                                                                                              \
        unsigned o = ord;                                                                                                                                                          \
        f = o & 1;                                                                                                                                                                 \
        o >>= 1;                                                                                                                                                                   \
        s = o & 1;                                                                                                                                                                 \
        o >>= 1;                                                                                                                                                                   \
        n = o & 1;                                                                                                                                                                 \
        o >>= 1;                                                                                                                                                                   \
        i = EulSafe[o & 3];                                                                                                                                                        \
        j = EulNext[i + n];                                                                                                                                                        \
        k = EulNext[i + 1 - n];                                                                                                                                                    \
        h = s ? k : i;                                                                                                                                                             \
    }

void CMatrix::ConvertToEulerAngles(float& x, float& y, float& z, int32 order)
{
    float m[3][3];
    m[0][0] = xx;
    m[0][1] = yx;
    m[0][2] = zx;
    m[1][0] = xy;
    m[1][1] = yy;
    m[1][2] = zy;
    m[2][0] = xz;
    m[2][1] = yz;
    m[2][2] = zz;

    int i, j, k, h, n, s, f;
    EulGetOrd(order, i, j, k, h, n, s, f);
    if (s == EulRepYes)
    {
        float sy = CMaths::Sqrt(m[i][j] * m[i][j] + m[i][k] * m[i][k]);
        if (sy > 16 * FLT_EPSILON)
        {
            x = CMaths::ATan2(m[i][j], m[i][k]);
            y = CMaths::ATan2(sy, m[i][i]);
            z = CMaths::ATan2(m[j][i], -m[k][i]);
        }
        else
        {
            x = CMaths::ATan2(-m[j][k], m[j][j]);
            y = CMaths::ATan2(sy, m[i][i]);
            z = 0.0f;
        }
    }
    else
    {
        float cy = CMaths::Sqrt(m[i][i] * m[i][i] + m[j][i] * m[j][i]);
        if (cy > 16 * FLT_EPSILON)
        {
            x = CMaths::ATan2(m[k][j], m[k][k]);
            y = CMaths::ATan2(-m[k][i], cy);
            z = CMaths::ATan2(m[j][i], m[i][i]);
        }
        else
        {
            x = CMaths::ATan2(-m[j][k], m[j][j]);
            y = CMaths::ATan2(-m[k][i], cy);
            z = 0.0f;
        }
    }
    if (n == EulParOdd)
    {
        x = -x;
        y = -y;
        z = -z;
    }
    if (f == EulFrmR)
    {
        float t = x;
        x = z;
        z = t;
    }
}

void CMatrix::ConvertFromEulerAngles(float x, float y, float z, int32 order)
{
    float M[3][3];
    float ti, tj, th, ci, cj, ch, si, sj, sh, cc, cs, sc, ss;
    int i, j, k, h, n, s, f;
    EulGetOrd(order, i, j, k, h, n, s, f);
    if (f == EulFrmR)
    {
        float t = x;
        x = z;
        z = t;
    }
    if (n == EulParOdd)
    {
        x = -x;
        y = -y;
        z = -z;
    }
    ti = x;
    tj = y;
    th = z;
    ci = CMaths::Cos(ti);
    cj = CMaths::Cos(tj);
    ch = CMaths::Cos(th);
    si = CMaths::Sin(ti);
    sj = CMaths::Sin(tj);
    sh = CMaths::Sin(th);
    cc = ci * ch;
    cs = ci * sh;
    sc = si * ch;
    ss = si * sh;
    if (s == EulRepYes)
    {
        M[i][i] = cj;
        M[i][j] = sj * si;
        M[i][k] = sj * ci;
        M[j][i] = sj * sh;
        M[j][j] = -cj * ss + cc;
        M[j][k] = -cj * cs - sc;
        M[k][i] = -sj * ch;
        M[k][j] = cj * sc + cs;
        M[k][k] = cj * cc - ss;
    }
    else
    {
        M[i][i] = cj * ch;
        M[i][j] = sj * sc - cs;
        M[i][k] = sj * cc + ss;
        M[j][i] = cj * sh;
        M[j][j] = sj * ss + cc;
        M[j][k] = sj * cs - sc;
        M[k][i] = -sj;
        M[k][j] = cj * si;
        M[k][k] = cj * ci;
    }
    xx = M[0][0];
    yx = M[0][1];
    zx = M[0][2];
    xy = M[1][0];
    yy = M[1][1];
    zy = M[1][2];
    xz = M[2][0];
    yz = M[2][1];
    zz = M[2][2];
}
