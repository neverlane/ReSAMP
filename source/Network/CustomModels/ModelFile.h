// what 0.3.DL's client looks at in a downloaded dff or txd before it takes it into the cache
#pragma once

#include "../../Core/_types.h"

#include <vector>

// a part of the file's data, never read past its end
struct SModelFileStream
{
    const uint8* pData = nullptr;
    uint32 nLength = 0;
    uint32 nPosition = 0;
    bool bEnded = false;

    uint32 Read(void* pOutput, uint32 nCount);            // what isn't there is zeros, NULL only skips it
    uint32 Skip(uint32 nCount);
    uint32 Remaining() const
    {
        return nLength - nPosition;
    }
    template <typename T>
    T Read()
    {
        T value = 0;
        Read(&value, sizeof(T));
        return value;
    }
};

struct SModelFileChunk
{
    uint32 nType = 0;
    uint32 nLength = 0;
    uint16 nBuild = 0;
    uint16 nVersion = 0;
    SModelFileStream stream;

    bool Read(SModelFileStream& input);            // false at the end
};

class CModelFile
{
public:
    uint32 GetError() const
    {
        return m_nError;
    }
    uint32 GetDetail() const
    {
        return m_nDetail;
    }

protected:
    bool Load(const char* szFile, SModelFileStream& stream);
    bool SetError(uint32 nError, uint32 nDetail = 0);            // the first one stays, returns false

private:
    std::vector<uint8> m_aData;
    uint32 m_nError = 0;
    uint32 m_nDetail = 0;
};

class CDffFile : public CModelFile
{
public:
    bool LoadFile(const char* szFile);
    bool ReadFrames();
    bool ReadGeometries();

private:
    bool ReadChildren(SModelFileStream& input);
    bool VerifyFrameExtension(SModelFileStream& input);
    bool ReadGeometry(SModelFileStream& input, uint16 nVersion);
    bool ReadMaterials(SModelFileStream& input);
    bool ReadMaterial(SModelFileStream& input);
    bool ReadExtensions(SModelFileStream& input);
    bool ReadSkin(SModelFileStream& input);

    SModelFileChunk m_Frames, m_GeometryList;
    bool m_bFrames = false, m_bGeometryList = false, m_bAtomic = false;
    uint32 m_nVertices = 0;
};

class CTxdFile : public CModelFile
{
public:
    bool LoadFile(const char* szFile);
    uint32 GetTextureCount() const
    {
        return m_nTextures;
    }

private:
    bool ReadChildren(SModelFileStream& input);
    bool ReadTexture(SModelFileStream& input);

    bool m_bStructure = false;
    uint16 m_nTextures = 0;
    uint16 m_nParsed = 0;
};
