#include "fxUtils.h"
#include "../Core/fileMgr.h"
#include "../../OSWrapper/arch64define.h"

u_native OpenFile(const char *pFilename, const char *pReadString)
{
    void *id = (void *)CFileMgr::OpenFile(pFilename, pReadString);
    return (u_native)id;
}

bool8 ReadLine(u_native id, char *pLine, int32 maxLen)
{
    return CFileMgr::ReadLine(id, pLine, maxLen);
}

int32 CloseFile(u_native id)
{
    int32 fileCloseResult = CFileMgr::CloseFile(id);
    return fileCloseResult;
}

FxPrtMult_c::FxPrtMult_c()
{
    m_red = 1.0f;
    m_green = 1.0f;
    m_blue = 1.0f;
    m_alpha = 1.0f;
    m_size = 1.0f;
    m_rot = 1.0f;
    m_life = 1.0f;
}

FxPrtMult_c::FxPrtMult_c(float red, float green, float blue, float alpha, float size, float rot, float life)
{
    m_red = red;
    m_green = green;
    m_blue = blue;
    m_alpha = alpha;
    m_size = size;
    m_rot = rot;
    m_life = life;
}

void FxPrtMult_c::SetUp(float red, float green, float blue, float alpha, float size, float rot, float life)
{
    m_red = red;
    m_green = green;
    m_blue = blue;
    m_alpha = alpha;
    m_size = size;
    m_rot = rot;
    m_life = life;
}
