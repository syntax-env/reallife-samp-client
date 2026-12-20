#include "Quaternion.h"

void CQuaternion::Set(const RwMatrix &mat)
{
    float t = mat.right.x + mat.up.y + mat.at.z;
    float rs;
    if (t >= 0.0f)
    {
        rs = CMaths::Sqrt(t + 1.0f);
        w = rs * 0.5f;
        rs = 0.5f / rs;
        x = rs * (mat.up.z - mat.at.y);
        y = rs * (mat.at.x - mat.right.z);
        z = rs * (mat.right.y - mat.up.x);
    }
    else if ((t = mat.right.x - mat.up.y - RwMatrixGetAt(&mat)->z) >= 0.0f)
    {
        rs = CMaths::Sqrt(t + 1.0f);
        x = rs * 0.5f;
        rs = 0.5f / rs;
        y = rs * (mat.up.x + mat.right.y);
        z = rs * (mat.at.x + mat.right.z);
        w = rs * (mat.up.z - mat.at.y);
    }
    else if ((t = mat.up.y - mat.right.x - RwMatrixGetAt(&mat)->z) >= 0.0f)
    {
        rs = CMaths::Sqrt(t + 1.0f);
        y = rs * 0.5f;
        rs = 0.5f / rs;
        w = rs * (mat.at.x - mat.right.z);
        x = rs * (mat.up.x - mat.right.y);
        z = rs * (mat.at.y + mat.up.z);
    }
    else
    {
        rs = CMaths::Sqrt(-mat.right.x - mat.up.y + RwMatrixGetAt(&mat)->z + 1.0f);
        z = rs * 0.5f;
        rs = 0.5f / rs;
        w = rs * (mat.right.y - mat.up.x);
        x = rs * (mat.at.x + mat.right.z);
        y = rs * (mat.at.y + mat.up.z);
    }
}

void CQuaternion::Set(float ax, float ay, float az)
{
    float cx = CMaths::Cos(ax * 0.5f);
    float cy = CMaths::Cos(ay * 0.5f);
    float cz = CMaths::Cos(az * 0.5f);

    float sx = CMaths::Sin(ax * 0.5f);
    float sy = CMaths::Sin(ay * 0.5f);
    float sz = CMaths::Sin(az * 0.5f);

    float cxcy = cx * cy;
    float sxsy = sx * sy;
    float sxcy = sx * cy;
    float cxsy = cx * sy;

    w = cz * cxcy + sz * sxsy;
    x = cxcy * sz - cz * sxsy;
    y = cz * sxcy + sz * cxsy;
    z = cz * cxsy - sxcy * sz;
}

void CQuaternion::Set(RwV3d *pVec, float fRotation)
{
    float fCosRotation = CMaths::Cos(fRotation * 0.5f);
    float fSinRotation = CMaths::Sin(fRotation * 0.5f);

    x = fSinRotation * pVec->x;
    y = fSinRotation * pVec->y;
    z = fSinRotation * pVec->z;
    w = fCosRotation;
}

void CQuaternion::Get(RwMatrix *pmat) const
{
    float x2 = x + x;
    float y2 = y + y;
    float z2 = z + z;

    float xx = x * x2;
    float xy = x * y2;
    float xz = x * z2;

    float yy = y * y2;
    float yz = y * z2;
    float zz = z * z2;

    float wx = w * x2;
    float wy = w * y2;
    float wz = w * z2;
    pmat->right.x = 1.0f - (yy + zz);
    pmat->up.x = xy - wz;
    pmat->at.x = xz + wy;
    pmat->right.y = xy + wz;
    pmat->up.y = 1.0f - (xx + zz);
    pmat->at.y = yz - wx;
    pmat->right.z = xz - wy;
    pmat->up.z = yz + wx;
    pmat->at.z = 1.0f - (xx + yy);
}

void CQuaternion::Get(float *pax, float *pay, float *paz) const
{
    // through the pointers, with saz and caz the arm64 DWARF's locals (lines 206-226)
    RwMatrix mat;

    Get(&mat);

    *paz = CMaths::ATan2(RwMatrixGetRight(&mat)->y, RwMatrixGetUp(&mat)->y);
    if (*paz < 0.0f)
        *paz += TWOPI;

    float saz = CMaths::Sin(*paz);
    float caz = CMaths::Cos(*paz);

    *pax = CMaths::ATan2(-RwMatrixGetAt(&mat)->y, RwMatrixGetRight(&mat)->y * saz + RwMatrixGetUp(&mat)->y * caz);
    if (*pax < 0.0f)
        *pax += TWOPI;

    *pay = CMaths::ATan2(-(mat.right.z * caz - mat.up.z * saz), mat.right.x * caz - mat.up.x * saz);
    if (*pay < 0.0f)
        *pay += TWOPI;
}

void CQuaternion::Get(RwV3d *pVec, float *fRotation) const
{
    *fRotation = CMaths::ACos(w * 2.0f);
    float fOOSinRotation = 1.0f / CMaths::Sin(*fRotation);
    pVec->x = x * fOOSinRotation;
    pVec->y = y * fOOSinRotation;
    pVec->z = z * fOOSinRotation;
}

void CQuaternion::Multiply(const CQuaternion &quat1, const CQuaternion &quat2)
{
    x = quat1.y * quat2.z - quat2.y * quat1.z;
    y = quat1.z * quat2.x - quat2.z * quat1.x;
    z = quat1.x * quat2.y - quat2.x * quat1.y;
    x += quat1.x * quat2.w + quat2.x * quat1.w;
    y += quat1.y * quat2.w + quat2.y * quat1.w;
    z += quat1.z * quat2.w + quat2.z * quat1.w;
    w = quat1.w * quat2.w - (quat1.x * quat2.x + quat1.y * quat2.y + quat1.z * quat2.z);
}

void CQuaternion::Slerp(const CQuaternion &quatStart, const CQuaternion &quatEnd, float fTheta, float fOOSinTheta,
                        float fInterpValue)
{
    float fAlpha, fBeta;

    if (fTheta == 0.0f)
        Copy(quatEnd);
    else
    {
        if (fTheta > PI / 2.0f)
        {
            fTheta = PI - fTheta;
            fAlpha = CMaths::Sin((1.0f - fInterpValue) * fTheta) * fOOSinTheta;
            fBeta = -CMaths::Sin(fTheta * fInterpValue) * fOOSinTheta;
        }
        else
        {
            fAlpha = CMaths::Sin((1.0f - fInterpValue) * fTheta) * fOOSinTheta;
            fBeta = CMaths::Sin(fTheta * fInterpValue) * fOOSinTheta;
        }
        x = fAlpha * quatStart.x + fBeta * quatEnd.x;
        y = fAlpha * quatStart.y + fBeta * quatEnd.y;
        z = fAlpha * quatStart.z + fBeta * quatEnd.z;
        w = fAlpha * quatStart.w + fBeta * quatEnd.w;
    }
}

void CQuaternion::Slerp(const CQuaternion &quatStart, const CQuaternion &quatEnd, float fInterpValue)
{
    float fTheta, fOOSinTheta;
    InitSlerp(quatStart, quatEnd, &fTheta, &fOOSinTheta);
    Slerp(quatStart, quatEnd, fTheta, fOOSinTheta, fInterpValue);
}
