// Euler angles in any order, after Ken Shoemake's "Euler Angle Conversion" (Graphics Gems IV).
#include <float.h>
#include "matrix.h"

#define EulFrmS 0
#define EulFrmR 1
#define EulRepNo 0
#define EulRepYes 1
#define EulParEven 0
#define EulParOdd 1
#define EulSafe "\000\001\002\000"
#define EulNext "\001\002\000\001"
// unpack an order: inner axis i, parity n, repetition s, frame f, and the other axes j, k (and h)
#define EulGetOrd(ord, i, j, k, h, n, s, f) \
    { \
        unsigned o = ord; \
        f = o & 1; \
        o >>= 1; \
        s = o & 1; \
        o >>= 1; \
        n = o & 1; \
        o >>= 1; \
        i = EulSafe[o & 3]; \
        j = EulNext[i + n]; \
        k = EulNext[i + 1 - n]; \
        h = s ? k : i; \
    }

void CMatrix::ConvertToEulerAngles(float &x, float &y, float &z, int32 order)
{
    float m[3][3];
    int i, j, k, h, n, s, f;

    m[0][0] = xx;
    m[0][1] = yx;
    m[0][2] = zx;
    m[1][0] = xy;
    m[1][1] = yy;
    m[1][2] = zy;
    m[2][0] = xz;
    m[2][1] = yz;
    m[2][2] = zz;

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
    float ci, cj, ch, si, sj, sh, cc, cs, sc, ss;
    int i, j, k, h, n, s, f;
    float m[3][3];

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
    ci = CMaths::Cos(x);
    cj = CMaths::Cos(y);
    ch = CMaths::Cos(z);
    si = CMaths::Sin(x);
    sj = CMaths::Sin(y);
    sh = CMaths::Sin(z);
    cc = ci * ch;
    cs = ci * sh;
    sc = si * ch;
    ss = si * sh;
    if (s == EulRepYes)
    {
        m[i][i] = cj;
        m[i][j] = sj * si;
        m[i][k] = sj * ci;
        m[j][i] = sj * sh;
        m[j][j] = -cj * ss + cc;
        m[j][k] = -cj * cs - sc;
        m[k][i] = -sj * ch;
        m[k][j] = cj * sc + cs;
        m[k][k] = cj * cc - ss;
    }
    else
    {
        m[i][i] = cj * ch;
        m[i][j] = sj * sc - cs;
        m[i][k] = sj * cc + ss;
        m[j][i] = cj * sh;
        m[j][j] = sj * ss + cc;
        m[j][k] = sj * cs - sc;
        m[k][i] = -sj;
        m[k][j] = cj * si;
        m[k][k] = cj * ci;
    }
    xx = m[0][0];
    yx = m[0][1];
    zx = m[0][2];
    xy = m[1][0];
    yy = m[1][1];
    zy = m[1][2];
    xz = m[2][0];
    yz = m[2][1];
    zz = m[2][2];
}
