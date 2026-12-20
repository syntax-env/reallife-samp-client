#include <stdlib.h>
#include <string.h>
#include "RQES2.h"
#include "../../src/texdb/batexdb.h"
#include "../../../../OSWrapper/OS_BASE/OS/OSDebug.h"

struct RQCompiledShader
{
    unsigned int codeHash;
    GLuint shaderId;
};

void ES2RQShaderBinding::Setup(GLuint forProgramID, const char *name)
{
    uniformID = glGetUniformLocation(forProgramID, name);
}

ES2AttributeVectorBinding ES2Shader::aBindings[1];
TDBArray<RQCompiledShader> pixelShaders;
TDBArray<RQCompiledShader> vertexShaders;
ES2Shader *ES2Shader::activeShader;

RQCompiledShader *GetCompiledShaderWithCode(const char *code, TDBArray<RQCompiledShader> &fromArray)
{
    unsigned int hash = HashString(code);
    for (unsigned int i = 0; i < fromArray.n(); i++)
    {
        if (fromArray[i].codeHash == hash)
            return &fromArray[i];
    }
    return NULL;
}

void OutputShaderCode(const char *source)
{
    char buffer[512];
    const char *start = source;
    bool tab = false;
    while (*source)
    {
        if (*source == ';' || *source == '{' || *source == '}')
        {
            if (*source == '}')
                tab = false;
            strcpy(buffer, tab ? "    " : "");
            strncat(buffer, start, source - start + 1);
            if (*source == '{')
                tab = true;
            OS_DebugOut(buffer);
            start = source + 1;
        }
        source++;
    }
}

bool ES2Shader::CheckCompile(GLuint shader, GLuint shaderType, const char *source)
{
    GLint success = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success)
    {
        char buffer[512];
        OutputShaderCode(source);
        int outLength;
        glGetShaderInfoLog(shader, 512, &outLength, buffer);  // the log isn't printed in this build
        return false;
    }
    return true;
}

void ES2Shader::InitializeAfterCompile()
{
    SetActive();

    GLint slot = glGetUniformLocation(fullProgram, "Diffuse");
    if (slot != -1)
        glUniform1i(slot, 0);
    slot = glGetUniformLocation(fullProgram, "EnvMap");
    if (slot != -1)
        glUniform1i(slot, 1);

    mBindings[SCM_ProjectionMatrix].Setup(fullProgram, "ProjMatrix");
    mBindings[SCM_ViewMatrix].Setup(fullProgram, "ViewMatrix");
    mBindings[SCM_ObjectMatrix].Setup(fullProgram, "ObjMatrix");
    mBindings[SCM_NormalMatrix].Setup(fullProgram, "NormalMatrix");
    vBindings[SCV_AmbientLightColor].Setup(fullProgram, "AmbientLightColor");
    vBindings[SCV_DirLightDiffuseColor].Setup(fullProgram, "DirLightDiffuseColor");
    vBindings[SCV_DirLightDirection].Setup(fullProgram, "DirLightDirection");
    vBindings[SCV_DirBackLightDirection].Setup(fullProgram, "DirBackLightDirection");
    vBindings[SCV_DirLight2DiffuseColor].Setup(fullProgram, "DirLight2DiffuseColor");
    vBindings[SCV_DirLight2Direction].Setup(fullProgram, "DirLight2Direction");
    vBindings[SCV_DirLight3DiffuseColor].Setup(fullProgram, "DirLight3DiffuseColor");
    vBindings[SCV_DirLight3Direction].Setup(fullProgram, "DirLight3Direction");
    vBindings[SCV_MaterialEmissive].Setup(fullProgram, "MaterialEmissive");
    vBindings[SCV_MaterialAmbient].Setup(fullProgram, "MaterialAmbient");
    vBindings[SCV_MaterialDiffuse].Setup(fullProgram, "MaterialDiffuse");
    vBindings[SCV_EnvMapCoefficient].Setup(fullProgram, "EnvMapCoefficient");
    vBindings[SCV_CameraPosition].Setup(fullProgram, "CameraPosition");
    vBindings[SCV_FogDistances].Setup(fullProgram, "FogDistances");
    vBindings[SCV_FogColor].Setup(fullProgram, "FogColor");
    vBindings[SCV_WaterSpecs].Setup(fullProgram, "WaterSpecs");
    vBindings[SCV_ContrastMult].Setup(fullProgram, "ContrastMult");
    vBindings[SCV_ContrastAdd].Setup(fullProgram, "ContrastAdd");
    vBindings[SCV_DetailTilingFactor].Setup(fullProgram, "DetailTiling");
    vBindings[SCV_AlphaModulate].Setup(fullProgram, "AlphaModulate");
    vBindings[SCV_ColorInterp].Setup(fullProgram, "ColorInterp");
    vBindings[SCV_RedGrade].Setup(fullProgram, "RedGrade");
    vBindings[SCV_GreenGrade].Setup(fullProgram, "GreenGrade");
    vBindings[SCV_BlueGrade].Setup(fullProgram, "BlueGrade");
    bonesLocation = glGetUniformLocation(fullProgram, "Bones");
}

ES2Shader::~ES2Shader()
{
    if (activeShader == this)
    {
        activeShader = NULL;
        glUseProgram(0);
    }
    glDeleteProgram(fullProgram);
    if (ownsPixelShader)
        glDeleteShader(pixelShader);
    if (ownsVertexShader)
        glDeleteShader(vertexShader);
}

bool ES2Shader::Build(const char *pCode, const char *vCode)
{
    fullProgram = glCreateProgram();

    RQCompiledShader *existingShader = GetCompiledShaderWithCode(pCode, pixelShaders);
    if (existingShader)
    {
        pixelShader = existingShader->shaderId;
        ownsPixelShader = false;
    }
    else
    {
        pixelShader = glCreateShader(GL_FRAGMENT_SHADER);
        ownsPixelShader = true;
        int length = strlen(pCode);
        const char *pixelSourceContents = pCode;
        glShaderSource(pixelShader, 1, &pixelSourceContents, &length);
        glCompileShader(pixelShader);
        if (CheckCompile(pixelShader, GL_FRAGMENT_SHADER, pCode) != true)
            return false;
        RQCompiledShader newShader;
        newShader.codeHash = HashString(pCode);
        newShader.shaderId = pixelShader;
        pixelShaders.Add(newShader);
    }

    existingShader = GetCompiledShaderWithCode(vCode, vertexShaders);
    if (existingShader)
    {
        vertexShader = existingShader->shaderId;
        ownsVertexShader = false;
    }
    else
    {
        vertexShader = glCreateShader(GL_VERTEX_SHADER);
        ownsVertexShader = true;
        int length = strlen(vCode);
        const char *vertexSourceContents = vCode;
        glShaderSource(vertexShader, 1, &vertexSourceContents, &length);
        glCompileShader(vertexShader);
        if (CheckCompile(vertexShader, GL_VERTEX_SHADER, vCode) != true)
            return false;
        RQCompiledShader newShader;
        newShader.codeHash = HashString(vCode);
        newShader.shaderId = vertexShader;
        vertexShaders.Add(newShader);
    }

    glAttachShader(fullProgram, vertexShader);
    glAttachShader(fullProgram, pixelShader);
    glBindAttribLocation(fullProgram, VAT_Position, "Position");
    glBindAttribLocation(fullProgram, VAT_TexCoord, "TexCoord0");
    glBindAttribLocation(fullProgram, VAT_Normal, "Normal");
    glBindAttribLocation(fullProgram, VAT_Color, "GlobalColor");
    glBindAttribLocation(fullProgram, VAT_BoneWeight, "BoneWeight");
    glBindAttribLocation(fullProgram, VAT_BoneIndices, "BoneIndices");
    glBindAttribLocation(fullProgram, VAT_Color2, "Color2");
    glLinkProgram(fullProgram);

    {
        GLint success = 0;
        glGetProgramiv(fullProgram, GL_LINK_STATUS, &success);
        if (!success)
        {
            OutputShaderCode(pCode);
            OutputShaderCode(vCode);
        }
    }

    InitializeAfterCompile();
    return true;
}

void ES2Shader::SetVectorConstant(RQShaderVectorConstantID id, const float *val, int numVals)
{
    switch (numVals)
    {
    case 1:
        vBindings[id].Set1(val[0]);
        break;
    case 2:
        vBindings[id].Set2(val);
        break;
    case 3:
        vBindings[id].Set3(val);
        break;
    case 4:
        vBindings[id].Set4((const RQVector *)val);
        break;
    }
}

void ES2Shader::SetColorAttribute(const float *val)
{
    aBindings[0].Set((const RQVector *)val);
}

void ES2Shader::SetMatrixConstant(RQShaderMatrixConstantID id, const float *val)
{
    mBindings[id].Set((const RQMatrix *)val);
}

void ES2Shader::SetBonesConstant(int boneCount, const float *val)
{
    renderQueue->PrepareFor(boneCount * 4 * sizeof(float) + 64);
    renderQueue->QueueCommand(rqSelectShader);
    {
        const RQShader *send = this;
        renderQueue->QueueData(&send, sizeof(send));
    }
    {
        const unsigned int send = RQCT_Bones;
        renderQueue->QueueData(&send, sizeof(send));
    }
    renderQueue->QueueData(&boneCount, sizeof(boneCount));
    renderQueue->QueueDataAligned(val, boneCount * 4 * sizeof(float));
    {
        const unsigned int send = RQCT_MAX;
        renderQueue->QueueData(&send, sizeof(send));
    }
    renderQueue->ApplyQueued();
}

void ES2Shader::SetActive()
{
    RQ_CheckThread();
    if (activeShader != this)
    {
        activeShader = this;
        glUseProgram(fullProgram);
    }
}

void ES2Shader::Select()
{
    renderQueue->PrepareFor(1024);
    renderQueue->QueueCommand(rqSelectShader);
    {
        const RQShader *send = this;
        renderQueue->QueueData(&send, sizeof(send));
    }
    for (unsigned int i = 0; i < SCV_MAX; i++)
        vBindings[i].Apply(i);
    for (unsigned int i = 0; i < SCM_MAX; i++)
    {
        if (i == SCM_NormalMatrix)
            mBindings[i].Apply33(i);
        else
            mBindings[i].Apply44(i);
    }
    for (unsigned int i = 0; i < 1; i++)
        aBindings[i].Apply(i);
    {
        const unsigned int send = RQCT_MAX;
        renderQueue->QueueData(&send, sizeof(send));
    }
    renderQueue->ApplyQueued();
}

RQShader *RQCreateShader(const char *pSource, const char *vSource, unsigned int flags)
{
    RQShader *ret = new ES2Shader();
    renderQueue->QueueCommand(rqBuildShader);
    {
        const void *send = ret;
        renderQueue->QueueData(&send, sizeof(send));
    }
    {
        const char *send = pSource;
        renderQueue->QueueData(&send, sizeof(send));
    }
    {
        const char *send = vSource;
        renderQueue->QueueData(&send, sizeof(send));
    }
    {
        const unsigned int send = flags;
        renderQueue->QueueData(&send, sizeof(send));
    }
    renderQueue->ApplyQueued();
    return ret;
}

void RQDeleteShader(RQShader *toDelete)
{
    renderQueue->QueueCommand(rqDeleteShader);
    {
        const RQShader *send = toDelete;
        renderQueue->QueueData(&send, sizeof(send));
    }
    renderQueue->ApplyQueued();
}

// Overwrites every occurrence of find in place: with must be as long as find, and gets no terminator
void strreplace(char *str, const char *find, const char *with)
{
    char *result = str;
    unsigned int length = strlen(with);
    while ((result = strstr(result, find)) != NULL)
        memcpy(result, with, length);
}

void RQ_Command_rqBuildShader(char *&qData)
{
    ES2Shader *shad = RQ_PopFromQueue<ES2Shader *>(qData);
    const char *p = RQ_PopFromQueue<const char *>(qData);
    const char *v = RQ_PopFromQueue<const char *>(qData);
    unsigned int flags = RQ_PopFromQueue<unsigned int>(qData);

    if (!shad->Build(p, v))
    {
        // retry with the alpha test commented out
        char pTemp[4096];
        strcpy(pTemp, p);
        strreplace(pTemp, "/*ATBEGIN*/", "/*ATBEGIN  ");
        strreplace(pTemp, "/*ATEND*/", "  ATEND*/");
        if (!shad->Build(pTemp, v))
        {
            // crash on purpose
            char *c = NULL;
            *c = 0;
        }
    }

    free((void *)p);
    free((void *)v);
    shad->flags = flags;
}

// The shader is followed by its constants, each a type, an index (none for RQCT_Bones, which has its count) and its
// data, up to RQCT_MAX (ES2Shader::Select, SetBonesConstant). Constants the program doesn't use (no uniform location)
// are skipped
void RQ_Command_rqSelectShader(char *&qData)
{
    ES2Shader *shad = RQ_PopFromQueue<ES2Shader *>(qData);
    shad->SetActive();

    RQConstantType ct = (RQConstantType)RQ_PopFromQueue<unsigned int>(qData);
    // A while with a pop before it and one at the body's end: SimplifyCFG sinks both pops into the loop header (the
    // DWARF has one inlined pop, call line 469, covering the pop before the first test and the latch's), and loop
    // rotation clones it back in front of the loop. uniformID's initialiser is a real load at the body's top, so the
    // header's exit test and the RQCT_Bones test aren't merged into a switch (which would stop the rotation); its
    // location list starts as [r5+0], the salvaged load, as in the original
    while (ct != RQCT_MAX)
    {
        GLint uniformID = shad->bonesLocation;
        unsigned int uniformIndex = -1;

        if (ct != RQCT_Bones)
        {
            uniformIndex = RQ_PopFromQueue<unsigned int>(qData);

            // Braced chain: the line table puts 400's test at column 15 (`} else if (ct`) and the vBindings load
            // on 403, two lines after it. The attribute's constant makes the test below true, so jump threading
            // sends it straight to its case (the original's 400 test branches to glVertexAttrib4fv)
            if (ct == RQCT_Mat33 || ct == RQCT_Mat44)
            {
                uniformID = shad->mBindings[uniformIndex].uniformID;
            }
            else if (ct == RQCT_Attribute)
            {
                uniformID = 0;
            }
            else
            {
                uniformID = shad->vBindings[uniformIndex].uniformID;
            }
        }

        if (uniformID >= 0)
        {
            switch (ct)
            {
            case RQCT_Float:
                glUniform1fv(uniformID, 1, (const GLfloat *)RQ_GetDataQueue(qData, sizeof(float)));
                break;
            case RQCT_Vec2:
                glUniform2fv(uniformID, 1, (const GLfloat *)RQ_GetDataQueue(qData, sizeof(float) * 2));
                break;
            case RQCT_Vec3:
                glUniform3fv(uniformID, 1, (const GLfloat *)RQ_GetDataQueue(qData, sizeof(float) * 3));
                break;
            case RQCT_Vec4:
                glUniform4fv(uniformID, 1, (const GLfloat *)RQ_GetDataQueue(qData, sizeof(float) * 4));
                break;
            case RQCT_Mat33:
            {
                const GLfloat *mat44 = (const GLfloat *)RQ_GetDataQueue(qData, sizeof(float) * 16);
                const GLfloat mat33[9] = {mat44[0], mat44[1], mat44[2], mat44[4], mat44[5],
                                          mat44[6], mat44[8], mat44[9], mat44[10]};
                glUniformMatrix3fv(uniformID, 1, GL_FALSE, mat33);
                break;
            }
            case RQCT_Mat44:
                glUniformMatrix4fv(uniformID, 1, GL_FALSE, (const GLfloat *)RQ_GetDataQueue(qData, sizeof(float) * 16));
                break;
            case RQCT_Bones:
            {
                int boneCount = RQ_PopFromQueue<int>(qData);
                glUniform4fv(uniformID, boneCount,
                             (const GLfloat *)RQ_GetDataQueue(qData, boneCount * 4 * sizeof(float)));
                break;
            }
            case RQCT_Attribute:
                glVertexAttrib4fv(VAT_Color, (const GLfloat *)RQ_GetDataQueue(qData, sizeof(float) * 4));
                break;
            }
        }
        else
        {
            switch (ct)
            {
            case RQCT_Float:
                RQ_GetDataQueue(qData, sizeof(float));
                break;
            case RQCT_Vec2:
                RQ_GetDataQueue(qData, sizeof(float) * 2);
                break;
            case RQCT_Vec3:
                RQ_GetDataQueue(qData, sizeof(float) * 3);
                break;
            case RQCT_Vec4:
                RQ_GetDataQueue(qData, sizeof(float) * 4);
                break;
            // Two blocks: as one, its doubled frequency puts it first in arm64's layout, before the Float/Vec2 block
            case RQCT_Mat33:
                RQ_GetDataQueue(qData, sizeof(float) * 16);
                break;
            case RQCT_Mat44:
                RQ_GetDataQueue(qData, sizeof(float) * 16);
                break;
            case RQCT_Bones:
            {
                int boneCount = RQ_PopFromQueue<int>(qData);
                RQ_GetDataQueue(qData, boneCount * 4 * sizeof(float));
                break;
            }
            }
        }
        ct = (RQConstantType)RQ_PopFromQueue<unsigned int>(qData);
    }
}

void RQ_Command_rqDeleteShader(char *&qData)
{
    ES2Shader *shader = RQ_PopFromQueue<ES2Shader *>(qData);
    delete shader;
}
