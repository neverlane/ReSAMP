#include "ModelCheck.h"

#include "../Collision/ColLoader.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColTriangle.h"
#include "../Collision/SurfaceTable.h"
#include "../World/2dEffect.h"
#include "../World/Fluff.h"

#include <math.h>
#include <string.h>

// renderware's chunks, those the readers look for or have a plugin for
enum
{
    CHUNK_NAOBJECT = 0x0,
    CHUNK_STRUCT = 0x1,
    CHUNK_STRING = 0x2,
    CHUNK_EXTENSION = 0x3,
    CHUNK_TEXTURE = 0x6,
    CHUNK_MATERIAL = 0x7,
    CHUNK_MATERIAL_LIST = 0x8,
    CHUNK_FRAME_LIST = 0xE,
    CHUNK_GEOMETRY = 0xF,
    CHUNK_CLUMP = 0x10,
    CHUNK_LIGHT = 0x12,
    CHUNK_ATOMIC = 0x14,
    CHUNK_TEXTURE_NATIVE = 0x15,
    CHUNK_TEXTURE_DICTIONARY = 0x16,
    CHUNK_GEOMETRY_LIST = 0x1A,
    CHUNK_ANIMATION = 0x1B,
    CHUNK_RIGHT_TO_RENDER = 0x1F,
    CHUNK_UV_ANIMATION_DICTIONARY = 0x2B,

    CHUNK_SKIN = 0x116,
    CHUNK_HIERARCHY = 0x11E,
    CHUNK_USER_DATA = 0x11F,
    CHUNK_MATERIAL_EFFECTS = 0x120,
    CHUNK_ANISOTROPY = 0x127,
    CHUNK_UV_ANIMATION = 0x135,
    CHUNK_BIN_MESH = 0x50E,
    CHUNK_NATIVE_DATA = 0x510,
    CHUNK_PIPELINE = 0x253F2F3,
    CHUNK_SPECULAR_MATERIAL = 0x253F2F6,
    CHUNK_2D_EFFECT = 0x253F2F8,
    CHUNK_NIGHT_COLORS = 0x253F2F9,
    CHUNK_REFLECTION_MATERIAL = 0x253F2FC,
    CHUNK_BREAKABLE = 0x253F2FD,
    CHUNK_FRAME_NAME = 0x253F2FE,
    CHUNK_SAMP_COLLISION = 0x253F2FF,            // 0.3.DL's. the game's own, 0x253F2FA, isn't used by sa-mp either
};

#define VERSION_WITH_GEOMETRY_LIST 0x30400
#define VERSION_WITHOUT_SURFACE 0x34000            // a geometry's own surface properties are gone from it on

#define MAX_FRAMES 255
#define MAX_MATERIALS 255
#define MAX_VERTICES 0xFFFF
#define MAX_TEXTURE_SETS 2
#define MAX_BONES 63            // 64 matrices fit in what the shaders and updateMatrices have, sa-mp takes one less
#define MAX_LIGHTS 128
#define MAX_2D_EFFECTS 200            // the model info counts them in a byte
#define MAX_UV_ANIMATIONS 64
#define MAX_TEXTURE_SIZE 2048
#define MAX_TEXTURES 1024
#define MAX_FRAME_NAME 24
#define MAX_TEXTURE_NAME 32
#define MAX_COORDINATE 20000.0f
#define MAX_COLLISION_SIZE 0x40000
#define SKIN_KEY_FRAME_SIZE 36
#define SHORTEST_UV_ANIMATION 0.001f

// a skin's bones the game places peds' things by, without asking if they're there
static const int32 s_aPedBones[] = {0, 1, 2, 3, 4, 5, 21, 22, 23, 24, 25, 31, 32, 33, 34, 35, 41, 42, 43, 44, 51, 52, 53, 54};

// where the game's reader is in the file. past a failure everything fails and reads zeros
class CModelReader
{
public:
    CModelReader(const uint8* pData, uint32 nSize) : m_pData(pData), m_nSize(nSize) {}

    const char* GetError() const
    {
        return m_szError;
    }
    // the first one stays
    bool Fail(const char* szError)
    {
        if (!m_szError)
            m_szError = szError;
        return false;
    }
    bool Expect(bool bValid, const char* szError)
    {
        return m_szError ? false : bValid || Fail(szError);
    }
    uint32 GetPosition() const
    {
        return m_nPosition;
    }
    uint32 Remaining() const
    {
        return m_nSize - m_nPosition;
    }
    const uint8* Take(uint64 nCount)
    {
        if (m_szError || nCount > Remaining())
        {
            Fail("cut short");
            return NULL;
        }
        const uint8* pTaken = m_pData + m_nPosition;
        m_nPosition += (uint32)nCount;
        return pTaken;
    }
    template <typename T>
    T Read()
    {
        T value = {};
        if (const uint8* pTaken = Take(sizeof(T)))
            memcpy((void*)&value, pTaken, sizeof(T));
        return value;
    }
    bool ReadFloats(uint64 nCount, float fMost, const char* szError)
    {
        const uint8* pFloats = Take(nCount * sizeof(float));
        for (uint64 i = 0; pFloats && i < nCount; i++)
        {
            float f;
            memcpy(&f, pFloats + i * sizeof(float), sizeof(f));
            // not a number is neither
            if (!(fabsf(f) <= fMost))
                return Fail(szError);
        }
        return pFloats != NULL;
    }
    bool ReadHeader(uint32& nType, uint32& nLength, uint32& nVersion)
    {
        nType = Read<uint32>();
        nLength = Read<uint32>();
        const uint32 nId = Read<uint32>();
        nVersion = nId & 0xFFFF0000 ? (nId >> 14 & 0x3FF00) + 0x30000 | (nId >> 16 & 0x3F) : nId << 8;
        return Expect(nLength <= Remaining(), "cut short");
    }
    // rw::findChunk, what isn't looked for is skipped. it never minds where the parent ends
    bool Find(uint32 nWanted, uint32& nLength, uint32& nVersion)
    {
        uint32 nType;
        while (ReadHeader(nType, nLength, nVersion))
        {
            if (nType == CHUNK_NAOBJECT)
                return Fail("a chunk is missing");
            if (nType == nWanted)
                return true;
            Take(nLength);
        }
        return false;
    }
    bool Find(uint32 nWanted)
    {
        uint32 nLength, nVersion;
        return Find(nWanted, nLength, nVersion);
    }
    // rw::PluginList::streamRead: fRead(type, length) takes a plugin's data and says so, or leaves it to be skipped
    template <typename F>
    bool ReadExtension(F fRead)
    {
        uint32 nLength, nVersion;
        if (!Find(CHUNK_EXTENSION, nLength, nVersion))
            return false;
        uint32 aSeen[16];
        uint32 nSeen = 0;
        while (nLength > 0)
        {
            uint32 nType, nData;
            if (!ReadHeader(nType, nData, nVersion) || !Expect(nLength >= 12 && nData <= nLength - 12, "an extension's length is wrong"))
                return false;
            nLength -= 12 + nData;
            const uint32 nStart = m_nPosition;
            if (!fRead(nType, nData))
            {
                if (!Take(nData))
                    return false;
                continue;
            }
            if (!Expect(m_nPosition - nStart == nData, "a plugin's length is wrong"))
                return false;
            // the readers take there to be nothing yet
            for (uint32 i = 0; i < nSeen; i++)
                if (aSeen[i] == nType)
                    return Fail("a plugin's data is there twice");
            if (nSeen < sizeof(aSeen) / sizeof(aSeen[0]))
                aSeen[nSeen++] = nType;
        }
        return !m_szError;
    }
    bool ReadName(uint32 nLength, uint32 nMost)
    {
        const uint8* pName = Take(nLength);
        return pName && Expect(nLength <= nMost && (nLength == 0 || memchr(pName, 0, nLength)), "a name is too long");
    }

private:
    const uint8* m_pData;
    uint32 m_nSize;
    uint32 m_nPosition = 0;
    const char* m_szError = NULL;
};

class CClumpCheck
{
public:
    CClumpCheck(CModelReader& reader, bool bPed) : m_Reader(reader), m_bPed(bPed) {}
    bool Read();

    ModelCheck::SCollision m_Collision = {0, 0};

private:
    bool ReadFrames();
    bool ReadHierarchy();
    bool ReadGeometry();
    bool ReadMaterials();
    bool ReadMaterial();
    bool ReadTexture();
    bool ReadMaterialEffects();
    bool ReadUVAnimation(uint32 nData);
    bool ReadBinMesh();
    bool ReadSkin();
    bool ReadPosition(CVector& position);
    bool Read2dEffects();
    bool ReadBreakable();
    bool ReadAtomic();
    bool ReadLight();
    bool ReadCollision(uint32 nData);

    CModelReader& m_Reader;
    bool m_bPed;
    uint32 m_nFrames = 0;
    uint32 m_nVertices = 0;
    uint32 m_nMaterials = 0;
    uint32 m_nBones = 0;
    uint32 m_nNodes = 0;
    bool m_bHierarchy = false;
    bool m_bBinMesh = false;
};

bool CClumpCheck::Read()
{
    CModelReader& r = m_Reader;
    uint32 nLength, nVersion;
    if (!r.Find(CHUNK_CLUMP) || !r.Find(CHUNK_STRUCT, nLength, nVersion))
        return false;
    if (!r.Expect(nVersion >= VERSION_WITH_GEOMETRY_LIST && nLength == 12, "too old a clump"))
        return false;
    const int32 nAtomics = r.Read<int32>();
    const int32 nLights = r.Read<int32>();
    const int32 nCameras = r.Read<int32>();
    if (!r.Expect(nAtomics == 1, "not one atomic") || !r.Expect(nLights >= 0 && nLights <= MAX_LIGHTS && nCameras == 0, "too many lights or cameras"))
        return false;
    if (!r.Find(CHUNK_FRAME_LIST) || !ReadFrames())
        return false;
    if (!r.Find(CHUNK_GEOMETRY_LIST) || !r.Find(CHUNK_STRUCT))
        return false;
    if (!r.Expect(r.Read<int32>() == 1, "not one geometry"))
        return false;
    if (!r.Find(CHUNK_GEOMETRY) || !ReadGeometry())
        return false;
    if (!r.Find(CHUNK_ATOMIC) || !ReadAtomic())
        return false;
    for (int32 i = 0; i < nLights; i++)
        if (!ReadLight())
            return false;
    if (!r.ReadExtension([&](uint32 nType, uint32 nData) {
            if (nType != CHUNK_SAMP_COLLISION)
                return false;
            ReadCollision(nData);
            return true;
        }))
        return false;
    if (m_bPed)
        return r.Expect(m_nBones > 0, "no skin") && r.Expect(m_nNodes == m_nBones, "the skin's bones aren't the hierarchy's");
    return true;
}

bool CClumpCheck::ReadFrames()
{
    struct SFrame
    {
        float aMatrix[12];
        int32 nParent;
        uint32 nFlags;
    };

    CModelReader& r = m_Reader;
    if (!r.Find(CHUNK_STRUCT))
        return false;
    m_nFrames = r.Read<uint32>();
    if (!r.Expect(m_nFrames > 0 && m_nFrames <= MAX_FRAMES, "too many frames or none"))
        return false;
    for (uint32 i = 0; i < m_nFrames; i++)
    {
        if (!r.ReadFloats(12, MAX_COORDINATE, "a frame's matrix isn't one"))
            return false;
        const int32 nParent = r.Read<int32>();
        r.Read<uint32>();
        // a frame hangs on one that's there already, and the clump has the first one's
        if (!r.Expect(i == 0 ? nParent < 0 : nParent >= 0 && nParent < (int32)i, "a frame's parent is wrong"))
            return false;
    }
    for (uint32 i = 0; i < m_nFrames; i++)
    {
        if (!r.ReadExtension([&](uint32 nType, uint32 nData) {
                switch (nType)
                {
                    case CHUNK_FRAME_NAME:
                        r.Take(nData);
                        r.Expect(nData < MAX_FRAME_NAME, "a frame's name is too long");
                        return true;
                    case CHUNK_HIERARCHY:
                        ReadHierarchy();
                        return true;
                    case CHUNK_USER_DATA:
                        r.Fail("user data");
                        return true;
                }
                return false;
            }))
            return false;
    }
    return true;
}

bool CClumpCheck::ReadHierarchy()
{
    enum
    {
        NODE_POP = 1,
        NODE_PUSH = 2,
        MATRIX_STACK = 64,
    };

    CModelReader& r = m_Reader;
    if (!r.Expect(r.Read<uint32>() == 0x100, "an unknown hierarchy"))
        return false;
    r.Read<int32>();            // the frame's id
    const uint32 nNodes = r.Read<uint32>();
    if (nNodes == 0)
        return true;
    if (!r.Expect(!m_bHierarchy, "two hierarchies") || !r.Expect(nNodes <= MAX_BONES, "too many bones"))
        return false;
    m_bHierarchy = true;
    m_nNodes = nNodes;
    if (!r.Expect(r.Read<uint32>() == 0, "the hierarchy's flags") || !r.Expect(r.Read<uint32>() == SKIN_KEY_FRAME_SIZE, "the hierarchy's key frames"))
        return false;

    int32 aIds[MAX_BONES];
    uint32 nDepth = 1;
    for (uint32 i = 0; i < nNodes; i++)
    {
        aIds[i] = r.Read<int32>();
        r.Read<int32>();
        const uint32 nFlags = r.Read<uint32>();
        nDepth += nFlags & NODE_PUSH ? 1 : 0;
        if (!r.Expect(nDepth < MATRIX_STACK && (!(nFlags & NODE_POP) || nDepth > 0), "the bones' tree is wrong"))
            return false;
        nDepth -= nFlags & NODE_POP ? 1 : 0;
    }
    for (int32 nBone : s_aPedBones)
    {
        bool bFound = !m_bPed;
        for (uint32 i = 0; i < nNodes && !bFound; i++)
            bFound = aIds[i] == nBone;
        if (!r.Expect(bFound, "a bone is missing"))
            return false;
    }
    return true;
}

bool CClumpCheck::ReadGeometry()
{
    enum
    {
        FLAG_TEXTURED = 0x4,
        FLAG_PRELIT = 0x8,
        FLAG_NORMALS = 0x10,
        FLAG_TEXTURED2 = 0x80,
        FLAG_NATIVE = 0x1000000,
    };

    CModelReader& r = m_Reader;
    uint32 nLength, nVersion;
    if (!r.Find(CHUNK_STRUCT, nLength, nVersion))
        return false;
    const uint32 nFlags = r.Read<uint32>();
    const uint32 nTriangles = r.Read<uint32>();
    m_nVertices = r.Read<uint32>();
    const uint32 nMorphTargets = r.Read<uint32>();
    if (nVersion < VERSION_WITHOUT_SURFACE)
        r.Take(12);
    uint32 nSets = nFlags >> 16 & 0xFF;
    if (nSets == 0)
        nSets = nFlags & FLAG_TEXTURED ? 1 : nFlags & FLAG_TEXTURED2 ? 2 : 0;
    if (!r.Expect(!(nFlags & FLAG_NATIVE), "another platform's geometry") || !r.Expect(m_nVertices > 0 && m_nVertices <= MAX_VERTICES, "too many vertices or none") ||
        !r.Expect(nMorphTargets == 1, "morph targets") || !r.Expect(nSets <= MAX_TEXTURE_SETS, "too many texture coordinates"))
        return false;

    if (nFlags & FLAG_PRELIT)
        r.Take((uint64)m_nVertices * 4);
    // some of the game's own aren't numbers, nothing but the gpu takes them
    r.Take((uint64)nSets * m_nVertices * 8);
    const uint8* pTriangles = r.Take((uint64)nTriangles * 8);
    uint32 nLastMaterial = 0;
    for (uint32 i = 0; pTriangles && i < nTriangles; i++)
    {
        uint16 aTriangle[4];            // two vertices, the material, the third vertex
        memcpy(aTriangle, pTriangles + i * 8, 8);
        if (!r.Expect(aTriangle[0] < m_nVertices && aTriangle[1] < m_nVertices && aTriangle[3] < m_nVertices, "a triangle's vertex isn't there"))
            return false;
        nLastMaterial = aTriangle[2] > nLastMaterial ? aTriangle[2] : nLastMaterial;
    }

    r.ReadFloats(4, MAX_COORDINATE, "the bounding sphere isn't one");
    const uint32 bVertices = r.Read<uint32>();
    const uint32 bNormals = r.Read<uint32>();
    if (!r.Expect(bVertices != 0, "no vertices") || !r.Expect((bNormals != 0) == ((nFlags & FLAG_NORMALS) != 0), "the normals aren't what the flags say"))
        return false;
    if (!r.ReadFloats((uint64)m_nVertices * 3, MAX_COORDINATE, "a vertex isn't a point"))
        return false;
    if (bNormals && !r.ReadFloats((uint64)m_nVertices * 3, MAX_COORDINATE, "a normal isn't one"))
        return false;

    if (!r.Find(CHUNK_MATERIAL_LIST) || !ReadMaterials())
        return false;
    if (!r.Expect(nLastMaterial < m_nMaterials, "a triangle's material isn't there"))
        return false;

    if (!r.ReadExtension([&](uint32 nType, uint32 nData) {
            switch (nType)
            {
                case CHUNK_BIN_MESH:
                    ReadBinMesh();
                    return true;
                case CHUNK_SKIN:
                    ReadSkin();
                    return true;
                case CHUNK_NIGHT_COLORS:
                    if (r.Read<uint32>())
                        r.Take((uint64)m_nVertices * 4);
                    return true;
                case CHUNK_2D_EFFECT:
                    Read2dEffects();
                    return true;
                case CHUNK_BREAKABLE:
                    ReadBreakable();
                    return true;
                case CHUNK_NATIVE_DATA:
                    r.Fail("another platform's geometry");
                    return true;
                case CHUNK_USER_DATA:
                    r.Fail("user data");
                    return true;
            }
            return false;
        }))
        return false;
    return r.Expect(m_bBinMesh, "no meshes");
}

bool CClumpCheck::ReadMaterials()
{
    CModelReader& r = m_Reader;
    if (!r.Find(CHUNK_STRUCT))
        return false;
    m_nMaterials = r.Read<uint32>();
    if (!r.Expect(m_nMaterials > 0 && m_nMaterials <= MAX_MATERIALS, "too many materials or none"))
        return false;
    int32 aIndices[MAX_MATERIALS];
    for (uint32 i = 0; i < m_nMaterials; i++)
        aIndices[i] = r.Read<int32>();
    for (uint32 i = 0; i < m_nMaterials; i++)
    {
        // the same as an earlier one, or its own
        if (aIndices[i] >= 0)
        {
            if (!r.Expect(aIndices[i] < (int32)i, "a material isn't there"))
                return false;
        }
        else if (!r.Find(CHUNK_MATERIAL) || !ReadMaterial())
            return false;
    }
    return !r.GetError();
}

bool CClumpCheck::ReadTexture()
{
    CModelReader& r = m_Reader;
    if (!r.Find(CHUNK_TEXTURE) || !r.Find(CHUNK_STRUCT))
        return false;
    r.Read<uint32>();            // the filtering
    for (int32 i = 0; i < 2; i++)
    {
        uint32 nLength, nVersion;
        if (!r.Find(CHUNK_STRING, nLength, nVersion) || !r.ReadName(nLength, MAX_TEXTURE_NAME))
            return false;
    }
    return r.ReadExtension([&](uint32 nType, uint32 nData) {
        if (nType == CHUNK_USER_DATA)
            r.Fail("user data");
        if (nType == CHUNK_ANISOTROPY)
            r.Read<uint32>();
        return nType == CHUNK_ANISOTROPY || nType == CHUNK_USER_DATA;
    });
}

bool CClumpCheck::ReadMaterial()
{
    CModelReader& r = m_Reader;
    uint32 nLength, nVersion;
    if (!r.Find(CHUNK_STRUCT, nLength, nVersion))
        return false;
    if (!r.Expect(nLength == 28 && nVersion >= VERSION_WITH_GEOMETRY_LIST, "too old a material"))
        return false;
    r.Take(12);            // the flags, the colour and an unused field
    const uint32 bTexture = r.Read<uint32>();
    r.ReadFloats(3, MAX_COORDINATE, "a material's surface isn't one");
    if (bTexture && !ReadTexture())
        return false;
    return r.ReadExtension([&](uint32 nType, uint32 nData) {
        switch (nType)
        {
            case CHUNK_MATERIAL_EFFECTS:
                ReadMaterialEffects();
                return true;
            case CHUNK_UV_ANIMATION:
                ReadUVAnimation(nData);
                return true;
            case CHUNK_REFLECTION_MATERIAL:
                // the scales and the shininess, and what was a pointer
                r.ReadFloats(5, MAX_COORDINATE, "a reflection isn't one");
                r.Expect(r.Read<uint32>() == 0, "a reflection's texture is a pointer");
                return true;
            case CHUNK_SPECULAR_MATERIAL:
                r.ReadFloats(1, MAX_COORDINATE, "a specularity isn't one");
                r.ReadName(24, 24);
                return true;
            case CHUNK_RIGHT_TO_RENDER:
                r.Read<uint64>();
                return true;
            case CHUNK_USER_DATA:
                r.Fail("user data");
                return true;
        }
        return false;
    });
}

bool CClumpCheck::ReadMaterialEffects()
{
    enum
    {
        EFFECT_BUMP = 1,
        EFFECT_ENVIRONMENT = 2,
        EFFECT_BUMP_ENVIRONMENT = 3,
        EFFECT_DUAL = 4,
        EFFECT_UV = 5,
        EFFECT_DUAL_UV = 6,
    };

    CModelReader& r = m_Reader;
    const uint32 nEffects = r.Read<uint32>();
    if (!r.Expect(nEffects <= EFFECT_DUAL_UV, "an unknown material effect"))
        return false;
    for (int32 i = 0; i < 2; i++)
    {
        const uint32 nEffect = r.Read<uint32>();
        const bool bBump = nEffects == EFFECT_BUMP || nEffects == EFFECT_BUMP_ENVIRONMENT;
        const bool bEnvironment = nEffects == EFFECT_ENVIRONMENT || nEffects == EFFECT_BUMP_ENVIRONMENT;
        const bool bDual = nEffects == EFFECT_DUAL || nEffects == EFFECT_DUAL_UV;
        switch (nEffect)
        {
            case EFFECT_BUMP:
                if (!r.Expect(bBump, "a material effect isn't the material's") || !r.ReadFloats(1, MAX_COORDINATE, "a material effect isn't one"))
                    return false;
                for (int32 nTexture = 0; nTexture < 2; nTexture++)
                    if (r.Read<uint32>() && !ReadTexture())
                        return false;
                break;
            case EFFECT_ENVIRONMENT:
                if (!r.Expect(bEnvironment, "a material effect isn't the material's") || !r.ReadFloats(1, MAX_COORDINATE, "a material effect isn't one"))
                    return false;
                r.Read<uint32>();            // the frame buffer's alpha
                if (r.Read<uint32>() && !ReadTexture())
                    return false;
                break;
            case EFFECT_DUAL:
            {
                const uint32 nSource = r.Read<uint32>(), nDestination = r.Read<uint32>();
                if (!r.Expect(bDual, "a material effect isn't the material's") || !r.Expect(nSource <= 11 && nDestination <= 11, "an unknown blend"))
                    return false;
                if (r.Read<uint32>() && !ReadTexture())
                    return false;
                break;
            }
            default:
                if (!r.Expect(nEffect == 0 || nEffect == EFFECT_UV, "an unknown material effect"))
                    return false;
        }
    }
    return true;
}

bool CClumpCheck::ReadUVAnimation(uint32 nData)
{
    CModelReader& r = m_Reader;
    if (!r.Find(CHUNK_STRUCT))
        return false;
    const uint32 nMask = r.Read<uint32>();
    for (uint32 i = 0; i < 8; i++)
        if (nMask & 1 << i && !r.ReadName(32, 32))
            return false;
    return true;
}

bool CClumpCheck::ReadBinMesh()
{
    CModelReader& r = m_Reader;
    m_bBinMesh = true;
    r.Read<uint32>();            // whether they're strips
    const uint32 nMeshes = r.Read<uint32>();
    const uint32 nTotal = r.Read<uint32>();
    if (!r.Expect(nMeshes <= m_nMaterials, "too many meshes"))
        return false;
    uint64 nIndices = 0;
    for (uint32 i = 0; i < nMeshes; i++)
    {
        const uint32 nCount = r.Read<uint32>();
        const uint32 nMaterial = r.Read<uint32>();
        if (!r.Expect(nMaterial < m_nMaterials, "a mesh's material isn't there"))
            return false;
        nIndices += nCount;
        const uint8* pIndices = r.Take((uint64)nCount * 4);
        for (uint32 j = 0; pIndices && j < nCount; j++)
        {
            uint32 nIndex;
            memcpy(&nIndex, pIndices + j * 4, 4);
            if (nIndex >= m_nVertices)
                return r.Fail("a mesh's vertex isn't there");
        }
    }
    return r.Expect(nIndices == nTotal, "the meshes don't add up");
}

bool CClumpCheck::ReadSkin()
{
    CModelReader& r = m_Reader;
    // an object has no hierarchy to pose one with
    if (!r.Expect(m_bPed, "a skin on an object"))
        return false;
    const uint32 nBones = r.Read<uint8>();
    const uint32 nUsedBones = r.Read<uint8>();
    const uint32 nWeights = r.Read<uint8>();
    r.Read<uint8>();
    if (!r.Expect(nBones > 0 && nBones <= MAX_BONES, "too many bones or none") || !r.Expect(nUsedBones > 0 && nUsedBones <= nBones, "the used bones are wrong") ||
        !r.Expect(nWeights <= 4, "too many weights"))
        return false;
    m_nBones = nBones;
    const uint8* pUsed = r.Take(nUsedBones);
    for (uint32 i = 0; pUsed && i < nUsedBones; i++)
        if (pUsed[i] >= nBones)
            return r.Fail("a used bone isn't there");
    const uint8* pIndices = r.Take((uint64)m_nVertices * 4);
    for (uint32 i = 0; pIndices && i < m_nVertices * 4; i++)
        if (pIndices[i] >= nBones)
            return r.Fail("a vertex' bone isn't there");
    if (!r.ReadFloats((uint64)m_nVertices * 4, 1000.0f, "a weight isn't one"))
        return false;
    // the fourth of each is anything
    for (uint32 i = 0; i < nBones * 4; i++)
        if (!r.ReadFloats(3, MAX_COORDINATE, "a bone's matrix isn't one") || !r.Take(4))
            return false;
    const uint32 nBoneLimit = r.Read<uint32>(), nMeshes = r.Read<uint32>(), nRuns = r.Read<uint32>();
    return r.Expect(!nBoneLimit && !nMeshes && !nRuns, "a split skin");
}

bool CClumpCheck::ReadPosition(CVector& position)
{
    CModelReader& r = m_Reader;
    position = r.Read<CVector>();
    return r.Expect(fabsf(position.x) <= MAX_COORDINATE && fabsf(position.y) <= MAX_COORDINATE && fabsf(position.z) <= MAX_COORDINATE, "a 2d effect's place isn't one");
}

// World/2dEffect.cpp's types and the sizes their data has. it would leave one of another size out, and take the next one
// from within one it has no data for
bool CClumpCheck::Read2dEffects()
{
    CModelReader& r = m_Reader;
    const uint32 nEffects = r.Read<uint32>();
    if (!r.Expect(nEffects <= MAX_2D_EFFECTS, "too many 2d effects"))
        return false;
    for (uint32 i = 0; i < nEffects; i++)
    {
        CVector position;
        if (!ReadPosition(position))
            return false;
        const uint32 nType = r.Read<uint32>();
        const uint32 nSize = r.Read<uint32>();
        const uint32 nStart = r.GetPosition();
        switch (nType)
        {
            case ET_LIGHT:
            {
                r.Take(20);            // the colour and the sizes
                r.Take(5);
                r.ReadName(EFFECT_TEXTURE_NAME_LENGTH, EFFECT_TEXTURE_NAME_LENGTH);
                r.ReadName(EFFECT_TEXTURE_NAME_LENGTH, EFFECT_TEXTURE_NAME_LENGTH);
                r.Take(nSize == 76 ? 3 : 7);            // the older ones have no direction
                break;
            }
            case ET_PARTICLE:
                r.ReadName(EFFECT_PARTICLE_NAME_LENGTH, EFFECT_PARTICLE_NAME_LENGTH);
                break;
            case ET_PEDQUEUE:
                r.Take(56);
                break;
            case ET_SUNGLARE:
                break;
            case ET_ENTRYEXIT:
                r.ReadFloats(7, MAX_COORDINATE, "an entrance isn't one");
                r.Take(nSize == sizeof(CEntryExitAttr) ? sizeof(CEntryExitAttr) - 28 : sizeof(CEntryExitAttr) - 32);
                break;
            case ET_ROADSIGN:
                r.ReadFloats(5, MAX_COORDINATE, "a road sign isn't one");
                r.Take(68);
                break;
            case ET_TRIGGERPOINT:
                r.Take(4);
                break;
            case ET_COVERPOINT:
                r.ReadFloats(2, MAX_COORDINATE, "a cover point isn't one");
                r.Take(4);
                break;
            case ET_ESCALATOR:
            {
                CVector bottom, top, end;
                if (!ReadPosition(bottom) || !ReadPosition(top) || !ReadPosition(end))
                    return false;
                r.Take(4);
                // CEscalator::AddThisOne's count, it has an array for them
                const int32 nSteps = 3 + (int32)((bottom - top).Magnitude() / ESCALATOR_STEP_LENGTH) + (int32)((position - bottom).Magnitude() / ESCALATOR_BIG_STEP_LENGTH) +
                                     (int32)((top - end).Magnitude() / ESCALATOR_BIG_STEP_LENGTH);
                if (!r.Expect(nSteps <= MAX_NUM_ESCALATOR_STEPS, "too long an escalator"))
                    return false;
                break;
            }
            default:
                return r.Fail("an unknown 2d effect");
        }
        if (!r.Expect(r.GetPosition() - nStart == nSize, "a 2d effect has another size"))
            return false;
    }
    return true;
}

bool CClumpCheck::ReadBreakable()
{
    CModelReader& r = m_Reader;
    if (!r.Read<uint32>())
        return true;
    // BreakInfo_tSerialize, the pointers in it are nobody's
    const uint8* pHeader = r.Take(0x34);
    if (!pHeader)
        return false;
    uint16 nVertices, nTriangles, nGroups;
    memcpy(&nVertices, pHeader + 4, 2);
    memcpy(&nTriangles, pHeader + 20, 2);
    memcpy(&nGroups, pHeader + 32, 2);
    if (!r.Expect(nVertices && nTriangles && nGroups, "nothing to break"))
        return false;
    r.ReadFloats(nVertices * 5, MAX_COORDINATE, "a broken piece isn't one");
    r.Take(nVertices * 4);
    const uint8* pIndices = r.Take(nTriangles * 6);
    const uint8* pOwners = r.Take(nTriangles * 2);
    if (!pOwners)
        return false;
    for (uint32 i = 0; i < nTriangles * 3u; i++)
    {
        uint16 nIndex;
        memcpy(&nIndex, pIndices + i * 2, 2);
        if (nIndex >= nVertices)
            return r.Fail("a broken piece's vertex isn't there");
    }
    for (uint32 i = 0; i < nTriangles; i++)
    {
        uint16 nGroup;
        memcpy(&nGroup, pOwners + i * 2, 2);
        if (nGroup >= nGroups)
            return r.Fail("a broken piece isn't there");
    }
    for (uint32 i = 0; i < nGroups * 2u; i++)
        if (!r.ReadName(MAX_TEXTURE_NAME, MAX_TEXTURE_NAME))
            return false;
    return r.ReadFloats(nGroups * 3, MAX_COORDINATE, "a broken piece's colour isn't one");
}

bool CClumpCheck::ReadAtomic()
{
    CModelReader& r = m_Reader;
    uint32 nLength, nVersion;
    if (!r.Find(CHUNK_STRUCT, nLength, nVersion) || !r.Expect(nVersion >= VERSION_WITH_GEOMETRY_LIST && nLength == 16, "too old an atomic"))
        return false;
    const uint32 nFrame = r.Read<uint32>();
    const uint32 nGeometry = r.Read<uint32>();
    r.Read<uint64>();            // the flags and an unused field
    if (!r.Expect(nFrame < m_nFrames, "the atomic's frame isn't there") || !r.Expect(nGeometry == 0, "the atomic's geometry isn't there"))
        return false;
    return r.ReadExtension([&](uint32 nType, uint32 nData) {
        switch (nType)
        {
            case CHUNK_RIGHT_TO_RENDER:
            {
                const uint32 nPlugin = r.Read<uint32>();
                r.Read<uint32>();
                r.Expect(nPlugin != CHUNK_SKIN || m_nBones, "a skin's pipeline without one");
                return true;
            }
            case CHUNK_MATERIAL_EFFECTS:
            case CHUNK_PIPELINE:
                r.Read<uint32>();
                return true;
            case CHUNK_SKIN:
                r.Fail("too old a skin");
                return true;
        }
        return false;
    });
}

bool CClumpCheck::ReadLight()
{
    CModelReader& r = m_Reader;
    if (!r.Find(CHUNK_STRUCT) || !r.Expect(r.Read<uint32>() < m_nFrames, "a light's frame isn't there") || !r.Find(CHUNK_LIGHT) || !r.Find(CHUNK_STRUCT))
        return false;
    // the radius, the colour, the cone and the type
    return r.ReadFloats(5, INFINITY, "a light isn't one") && r.Take(4) && r.ReadExtension([](uint32, uint32) { return false; });
}

static bool IsBetween(float f, float fMost)
{
    return fabsf(f) <= fMost;
}

// 0.3.DL's client takes the third version alone, and leaves the rest without their own
bool CClumpCheck::ReadCollision(uint32 nData)
{
    // CColLoader's file structure, as LoadModelVer2 reads it. the offsets count from the header's size field
    struct SFile
    {
        float aBox[6];
        float aSphere[4];
        int16 nSpheres, nBoxes, nTriangles;
        int8 nLines;
        uint8 nLevel;
        uint32 nFlags;
        uint32 nSphereOffset, nBoxOffset, nLineOffset, nVertexOffset, nTriangleOffset, nPlaneOffset;
        int32 nShadowTriangles;
        uint32 nShadowVertexOffset, nShadowTriangleOffset;
    };
    enum
    {
        FLAG_HAS_VOLUMES = 2,
        FLAG_HAS_SECTIONS = 8,
        OFFSETS_BEFORE_DATA = sizeof(tColHeader) - 4 + sizeof(SFile),
    };
    static_assert(sizeof(SFile) == 88, "as COL3_MODEL_SIZE");

    CModelReader& r = m_Reader;
    const uint32 nStart = r.GetPosition();
    const uint8* pRecord = r.Take(nData);
    if (!pRecord)
        return false;
    if (nData < sizeof(tColHeader) + sizeof(SFile) || nData > MAX_COLLISION_SIZE)
        return true;
    tColHeader header;
    memcpy(&header, pRecord, sizeof(header));
    if (header.tag != COL_FILE_TAG_COL3 || header.size > (int32)nData - 8 || header.size < (int32)(COL_HEADER_SIZE_COUNTED + sizeof(SFile)))
        return true;
    const uint32 nModel = header.size - COL_HEADER_SIZE_COUNTED;
    SFile file;
    memcpy(&file, pRecord + sizeof(tColHeader), sizeof(file));
    const uint8* pModel = pRecord + sizeof(tColHeader) + sizeof(SFile);
    const uint32 nModelData = nModel - sizeof(SFile);

    for (float f : file.aBox)
        if (!IsBetween(f, MAX_COORDINATE))
            return r.Fail("the collision's box isn't one");
    for (float f : file.aSphere)
        if (!IsBetween(f, MAX_COORDINATE))
            return r.Fail("the collision's sphere isn't one");
    if (!r.Expect(file.aBox[0] <= file.aBox[3] && file.aBox[1] <= file.aBox[4] && file.aBox[2] <= file.aBox[5] && file.aSphere[3] >= 0.0f, "the collision's bounds are wrong"))
        return false;
    if (!r.Expect(file.nSpheres >= 0 && file.nBoxes >= 0 && file.nTriangles >= 0 && file.nLines == 0 && file.nShadowTriangles >= 0, "the collision's counts are wrong"))
        return false;
    if (!r.Expect(nModelData || !(file.nFlags & FLAG_HAS_VOLUMES), "the collision is empty"))
        return false;

    // NULL with the failure set if it isn't within the data
    auto GetArray = [&](uint32 nOffset, uint64 nBytes, uint32 nAlignment) -> const uint8* {
        const bool bThere = nOffset >= OFFSETS_BEFORE_DATA && nOffset - OFFSETS_BEFORE_DATA <= nModelData && nBytes <= nModelData - (nOffset - OFFSETS_BEFORE_DATA) &&
                            (nOffset - OFFSETS_BEFORE_DATA) % nAlignment == 0;
        return r.Expect(bThere, "the collision's data isn't there") ? pModel + (nOffset - OFFSETS_BEFORE_DATA) : NULL;
    };
    auto CheckTriangles = [&](uint32 nOffset, uint32 nVertexOffset, uint32 nTriangles) {
        const uint8* pTriangles = GetArray(nOffset, (uint64)nTriangles * sizeof(CColTriangle), 2);
        uint32 nVertices = 0;
        for (uint32 i = 0; pTriangles && i < nTriangles; i++)
        {
            CColTriangle triangle;
            memcpy(&triangle, pTriangles + i * sizeof(CColTriangle), sizeof(triangle));
            for (uint16 nIndex : {triangle.m_nIndex1, triangle.m_nIndex2, triangle.m_nIndex3})
                nVertices = nIndex >= nVertices ? nIndex + 1 : nVertices;
            if (!r.Expect(triangle.m_nSurfaceType < NUM_SURFACE_TYPES, "an unknown surface"))
                return false;
        }
        return pTriangles && GetArray(nVertexOffset, (uint64)nVertices * sizeof(CollisionVector), 2);
    };

    if (file.nSpheres)
    {
        const uint8* pSpheres = GetArray(file.nSphereOffset, file.nSpheres * sizeof(CColSphere), 4);
        for (int32 i = 0; pSpheres && i < file.nSpheres; i++)
        {
            CColSphere sphere;
            memcpy((void*)&sphere, pSpheres + i * sizeof(CColSphere), sizeof(sphere));
            const CVector& centre = sphere.m_vecCentre;
            if (!r.Expect(IsBetween(centre.x, MAX_COORDINATE) && IsBetween(centre.y, MAX_COORDINATE) && IsBetween(centre.z, MAX_COORDINATE) &&
                              IsBetween(sphere.m_fRadius, MAX_COORDINATE) && sphere.m_fRadius >= 0.0f,
                          "a collision sphere isn't one") ||
                !r.Expect(sphere.m_data.m_nSurfaceType < NUM_SURFACE_TYPES, "an unknown surface"))
                return false;
        }
    }
    if (file.nBoxes)
    {
        const uint8* pBoxes = GetArray(file.nBoxOffset, file.nBoxes * sizeof(CColBox), 4);
        for (int32 i = 0; pBoxes && i < file.nBoxes; i++)
        {
            CColBox box;
            memcpy((void*)&box, pBoxes + i * sizeof(CColBox), sizeof(box));
            for (const CVector& v : {box.m_vecMin, box.m_vecMax})
                if (!r.Expect(IsBetween(v.x, MAX_COORDINATE) && IsBetween(v.y, MAX_COORDINATE) && IsBetween(v.z, MAX_COORDINATE), "a collision box isn't one"))
                    return false;
            if (!r.Expect(box.m_data.m_nSurfaceType < NUM_SURFACE_TYPES, "an unknown surface"))
                return false;
        }
    }
    if (file.nTriangles && !CheckTriangles(file.nTriangleOffset, file.nVertexOffset, file.nTriangles))
        return false;
    if (file.nTriangles && file.nFlags & FLAG_HAS_SECTIONS)
    {
        // they go down from the triangles, their count first
        const uint8* pCount = GetArray(file.nTriangleOffset - 4, 4, 2);
        if (!pCount)
            return false;
        int32 nSections;
        memcpy(&nSections, pCount, 4);
        const uint8* pSections = r.Expect(nSections >= 0 && nSections <= file.nTriangles, "the collision's sections are wrong")
                                     ? GetArray(file.nTriangleOffset - 4 - nSections * sizeof(CColModelSection), nSections * sizeof(CColModelSection), 2)
                                     : NULL;
        if (!pSections)
            return false;
        for (int32 i = 0; i < nSections; i++)
        {
            CColModelSection section;
            memcpy((void*)&section, pSections + i * sizeof(CColModelSection), sizeof(section));
            if (!r.Expect(section.startIndex >= 0 && section.startIndex <= section.endIndex && section.endIndex < file.nTriangles, "the collision's sections are wrong"))
                return false;
        }
    }
    else if (file.nFlags & FLAG_HAS_SECTIONS)
        return r.Fail("the collision's sections are wrong");
    if (file.nShadowTriangles && file.nShadowTriangleOffset && file.nShadowVertexOffset &&
        !CheckTriangles(file.nShadowTriangleOffset, file.nShadowVertexOffset, file.nShadowTriangles))
        return false;

    m_Collision.nOffset = nStart + sizeof(tColHeader);
    m_Collision.nSize = nModel;
    return true;
}

// rw::UVAnimDictionary::streamRead, it can come before an object's clump
static bool ReadUVAnimations(CModelReader& r)
{
    struct SKey
    {
        float aValues[7];            // the time and the matrix or its parts
        int32 nPrevious;
    };

    if (!r.Find(CHUNK_STRUCT))
        return false;
    const uint32 nAnimations = r.Read<uint32>();
    if (!r.Expect(nAnimations <= MAX_UV_ANIMATIONS, "too many texture animations"))
        return false;
    for (uint32 i = 0; i < nAnimations; i++)
    {
        if (!r.Find(CHUNK_ANIMATION))
            return false;
        const uint32 nVersion = r.Read<uint32>();
        const uint32 nType = r.Read<uint32>();
        const uint32 nKeys = r.Read<uint32>();
        r.Read<uint32>();            // the flags
        const float fDuration = r.Read<float>();
        r.Read<uint32>();
        // the interpolator takes the durations off the time one by one
        if (!r.Expect(nVersion == 0x100 && (nType == 0x1C0 || nType == 0x1C1), "an unknown texture animation") ||
            !r.Expect(fDuration == 0.0f || (fDuration >= SHORTEST_UV_ANIMATION && fDuration <= MAX_COORDINATE), "a texture animation's length is wrong") || !r.ReadName(32, 32))
            return false;
        r.Take(8 * 4);            // the nodes' channels
        const uint8* pKeys = r.Take((uint64)nKeys * sizeof(SKey));
        if (!pKeys)
            return false;
        // the first key that follows the first of all is past the nodes' first ones, two of each are there at least
        uint32 nNodes = 0;
        for (uint32 j = 0; j < nKeys; j++)
        {
            SKey key;
            memcpy(&key, pKeys + j * sizeof(SKey), sizeof(key));
            for (float f : key.aValues)
                if (!r.Expect(IsBetween(f, MAX_COORDINATE), "a texture animation's key isn't one"))
                    return false;
            if (nNodes == 0 && key.nPrevious == 0)
                nNodes = j;
            if (nNodes != 0 && j >= nNodes && !r.Expect(key.nPrevious >= 0 && key.nPrevious < (int32)j, "a texture animation's key follows none"))
                return false;
        }
        if (!r.Expect(nNodes > 0 && nNodes <= 8 && nNodes * 2 <= nKeys, "a texture animation's keys are wrong"))
            return false;
    }
    return !r.GetError();
}

const char* ModelCheck::CheckObject(const uint8* pData, uint32 nSize, SCollision& collision)
{
    collision = {0, 0};
    CModelReader animations(pData, nSize);
    uint32 nType, nLength, nVersion;
    if (animations.ReadHeader(nType, nLength, nVersion) && nType == CHUNK_UV_ANIMATION_DICTIONARY)
        ReadUVAnimations(animations);
    if (animations.GetError())
        return animations.GetError();

    CModelReader reader(pData, nSize);
    CClumpCheck clump(reader, false);
    if (clump.Read())
        collision = clump.m_Collision;
    return reader.GetError();
}

const char* ModelCheck::CheckPed(const uint8* pData, uint32 nSize)
{
    CModelReader reader(pData, nSize);
    CClumpCheck(reader, true).Read();
    return reader.GetError();
}

// a texture's levels are to be as big as the raster makes them, what's read goes straight into it
static bool ReadTextureNative(CModelReader& r)
{
    enum
    {
        PLATFORM_D3D8 = 8,
        PLATFORM_D3D9 = 9,
        FORMAT_1555 = 0x100,
        FORMAT_8888 = 0x500,
        FORMAT_888 = 0x600,
        FORMAT_555 = 0xA00,
        FORMAT_AUTO_MIPMAPS = 0x1000,
        FORMAT_PALETTE_256 = 0x2000,
        FORMAT_PALETTE_16 = 0x4000,
        FORMAT_MIPMAPS = 0x8000,
        FLAG_CUBE = 2,
        FLAG_COMPRESSED = 8,
        TYPE_TEXTURE = 4,
    };
    struct SHeader
    {
        uint32 nPlatform;
        uint32 nFilter;
        char szName[MAX_TEXTURE_NAME];
        char szMask[MAX_TEXTURE_NAME];
        uint32 nFormat;
        uint32 nD3dFormat;
        uint16 nWidth, nHeight;
        uint8 nDepth, nLevels, nType, nFlags;
    };

    if (!r.Find(CHUNK_STRUCT))
        return false;
    const SHeader header = r.Read<SHeader>();
    const bool bD3d9 = header.nPlatform == PLATFORM_D3D9;
    if (!r.Expect(bD3d9 || header.nPlatform == PLATFORM_D3D8, "another platform's texture") ||
        !r.Expect(memchr(header.szName, 0, sizeof(header.szName)) && memchr(header.szMask, 0, sizeof(header.szMask)), "a texture's name is too long") ||
        !r.Expect(header.nWidth && header.nHeight && header.nWidth <= MAX_TEXTURE_SIZE && header.nHeight <= MAX_TEXTURE_SIZE, "a texture's size is wrong") ||
        !r.Expect(header.nType == TYPE_TEXTURE && !(header.nFormat & 0xFF & ~TYPE_TEXTURE) && !(header.nFormat & 0xFFFF0000), "a texture's type is wrong"))
        return false;

    uint32 nBlock = 0, nPixel = 0;
    if (bD3d9 ? (header.nFlags & FLAG_COMPRESSED) != 0 : header.nFlags != 0)
    {
        uint32 nDxt = header.nFlags;
        if (bD3d9)
            nDxt = header.nD3dFormat == 0x31545844 ? 1 : header.nD3dFormat == 0x33545844 ? 3 : header.nD3dFormat == 0x35545844 ? 5 : 0;
        if (!r.Expect(nDxt == 1 || nDxt == 3 || nDxt == 5, "an unknown compression"))
            return false;
        nBlock = nDxt == 1 ? 8 : 16;
    }
    else
    {
        // those the renderer can take, sa-mp's way through d3d has a few more
        switch (header.nFormat & 0xF00)
        {
            case FORMAT_1555:
            case FORMAT_555:
                nPixel = 2;
                break;
            case FORMAT_8888:
            case FORMAT_888:
                nPixel = 4;
                break;
            default:
                return r.Fail("an unknown pixel format");
        }
    }
    const uint32 nPalette = header.nFormat & (FORMAT_PALETTE_256 | FORMAT_PALETTE_16);
    if (!r.Expect(!(bD3d9 && header.nFlags & FLAG_CUBE), "a cube map") || !r.Expect(!nPalette || nPixel == 4, "a palette with no use for it"))
        return false;
    if (nPalette)
    {
        r.Take(nPalette & FORMAT_PALETTE_16 ? 4 * 32 : 4 * 256);
        nPixel = 1;
    }

    uint32 nMostLevels = 0;
    for (uint32 nSize = header.nWidth > header.nHeight ? header.nWidth : header.nHeight; nSize; nSize /= 2)
        nMostLevels++;
    if (!(header.nFormat & FORMAT_MIPMAPS) || header.nFormat & FORMAT_AUTO_MIPMAPS)
        nMostLevels = 1;
    if (!r.Expect(header.nLevels > 0, "a texture without any"))
        return false;
    uint32 nWidth = header.nWidth, nHeight = header.nHeight;
    for (uint32 i = 0; i < header.nLevels; i++)
    {
        const uint32 nSize = r.Read<uint32>();
        // the rest are skipped
        if (i < nMostLevels)
        {
            const uint32 nWanted = nBlock ? (nWidth + 3) / 4 * ((nHeight + 3) / 4) * nBlock : nWidth * nHeight * nPixel;
            if (!r.Expect(nSize == nWanted || (nSize == 0 && i > 0), "a texture's level has another size"))
                return false;
        }
        if (!r.Take(nSize))
            return false;
        nWidth = nWidth > 1 ? nWidth / 2 : 1;
        nHeight = nHeight > 1 ? nHeight / 2 : 1;
    }
    return true;
}

const char* ModelCheck::CheckTxd(const uint8* pData, uint32 nSize)
{
    CModelReader reader(pData, nSize);
    uint32 nLength, nVersion;
    if (!reader.Find(CHUNK_TEXTURE_DICTIONARY) || !reader.Find(CHUNK_STRUCT, nLength, nVersion) || !reader.Expect(nLength == 4, "a dictionary's header is wrong"))
        return reader.GetError();
    const uint32 nTextures = reader.Read<uint16>();
    reader.Read<uint16>();            // the device
    reader.Expect(nTextures <= MAX_TEXTURES, "too many textures");
    for (uint32 i = 0; i < nTextures && !reader.GetError(); i++)
        if (reader.Find(CHUNK_TEXTURE_NATIVE))
            ReadTextureNative(reader);
    return reader.GetError();
}
