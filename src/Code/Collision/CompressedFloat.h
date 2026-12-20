#pragma once

#include "../Core/Endianness.h"
#include "../Maths/Quaternion.h"
#include "../Maths/Vector.h"

class CVector;
struct CompressedQuat;

typedef int16 CompressedFloat;

typedef int8 CompressedFloat8;

struct CompressedVector
{
    CompressedFloat x;
    CompressedFloat y;
    CompressedFloat z;
};

struct CompressedQuat
{
    CompressedFloat x;
    CompressedFloat y;
    CompressedFloat z;
    CompressedFloat w;
};

inline CompressedFloat CompressNormalFloat(const float f)
{
    return f * 4096.0f;
}

inline float DecompressNormalFloat(const CompressedFloat i)
{
    return i / 4096.0f;
}

inline void CompressQuaternion(CompressedQuat &cq, const QuaternionData &q)
{
    cq.x = CompressNormalFloat(q.v[0]);
    cq.y = CompressNormalFloat(q.v[1]);
    cq.z = CompressNormalFloat(q.v[2]);
    cq.w = CompressNormalFloat(q.v[3]);
}

inline void DecompressQuaternion(QuaternionData &q, const CompressedQuat &cq)
{
    q.v[0] = DecompressNormalFloat(cq.x);
    q.v[1] = DecompressNormalFloat(cq.y);
    q.v[2] = DecompressNormalFloat(cq.z);
    q.v[3] = DecompressNormalFloat(cq.w);
}

inline CompressedFloat8 CompressTranslationFloat8(const float f)
{
    return f * 8.0f;
}

inline float DecompressTranslationFloat8(const CompressedFloat8 i)
{
    return i / 8.0f;
}

typedef class CVector CollisionVector;

typedef float CollisionFloat;

inline void CompressTranslationVector(CollisionVector &cv, const CVector &v)
{
    cv = v;
}  // collision vectors aren't compressed here

inline void DecompressTranslationVector(CVector &v, const CollisionVector &cv)
{
    v = cv;
}
