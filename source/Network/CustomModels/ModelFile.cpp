#include "ModelFile.h"

#include "../../Core/Platform/platform.h"

#include <string.h>

// renderware's chunks
enum
{
    CHUNK_STRUCT = 0x1,
    CHUNK_STRING = 0x2,
    CHUNK_EXTENSION = 0x3,
    CHUNK_TEXTURE = 0x6,
    CHUNK_MATERIAL = 0x7,
    CHUNK_MATERIAL_LIST = 0x8,
    CHUNK_FRAME_LIST = 0xE,
    CHUNK_GEOMETRY = 0xF,
    CHUNK_CLUMP = 0x10,
    CHUNK_ATOMIC = 0x14,
    CHUNK_TEXTURE_NATIVE = 0x15,
    CHUNK_TEXTURE_DICTIONARY = 0x16,
    CHUNK_GEOMETRY_LIST = 0x1A,
    CHUNK_UV_ANIMATION_DICTIONARY = 0x2B,

    CHUNK_MORPH = 0x105,
    CHUNK_SKIN = 0x116,
    CHUNK_MATERIAL_EFFECTS = 0x120,
    CHUNK_UV_ANIMATION = 0x135,
    CHUNK_BIN_MESH = 0x50E,
    CHUNK_SPECULAR_MATERIAL = 0x253F2F6,
    CHUNK_2D_EFFECT = 0x253F2F8,
    CHUNK_NIGHT_COLORS = 0x253F2F9,
    CHUNK_REFLECTION_MATERIAL = 0x253F2FC,
    CHUNK_BREAKABLE = 0x253F2FD,
    CHUNK_FRAME_NAME = 0x253F2FE,
};

// a dff's
#define ERROR_NOT_A_CLUMP 44000
#define ERROR_TOO_SHORT 0xABE1
#define ERROR_UNKNOWN_EXTENSION 0xABE2
#define ERROR_VERTICES 0xABE4
#define ERROR_TRIANGLES 0xABE5
#define ERROR_GEOMETRIES 0xABE6
#define ERROR_STRUCTURE 0xABE7
#define ERROR_TEXTURES 0xABE8
#define ERROR_MATERIALS 0xABE9
#define ERROR_FRAMES 0xABEC
#define ERROR_FRAME_NAME 0xABEE
#define ERROR_GEOMETRY_LISTS 0xABEF
#define ERROR_FRAME_LISTS 0xABF0
#define ERROR_ATOMICS 0xABF1
#define ERROR_NO_EXTENSION 0xABF2
#define ERROR_NO_MATERIAL_LIST 0xABF3
// a txd's
#define ERROR_NOT_A_DICTIONARY 54000
#define ERROR_TEXTURE_COUNT 0xD2F2
#define ERROR_TEXTURE_NAME 0xD2F5
#define ERROR_TEXTURE_PLATFORM 0xD2F6
#define ERROR_TEXTURE_SIZE 0xD2F7

struct SChunkHeader
{
    uint32 nType;
    uint32 nLength;
    uint32 nVersion;
};

uint32 SModelFileStream::Read(void* pOutput, uint32 nCount)
{
    const uint32 nWanted = nCount;
    if (nCount > Remaining())
        nCount = Remaining();
    if (pOutput)
    {
        if (nCount)
            memcpy(pOutput, pData + nPosition, nCount);
        memset((uint8*)pOutput + nCount, 0, nWanted - nCount);
    }
    if (nCount)
    {
        nPosition += nCount;
        bEnded = nPosition == nLength;
    }
    return nCount;
}

uint32 SModelFileStream::Skip(uint32 nCount)
{
    if (nCount < Remaining())
        nPosition += nCount;
    else
    {
        nPosition = nLength;
        bEnded = true;
    }
    return nPosition;
}

bool SModelFileChunk::Read(SModelFileStream& input)
{
    if (!input.nLength || input.bEnded)
        return false;
    nType = input.Read<uint32>();
    nLength = input.Read<uint32>();
    nBuild = input.Read<uint16>();
    nVersion = input.Read<uint16>();
    stream = SModelFileStream();
    stream.pData = input.pData + input.nPosition;
    stream.nLength = nLength < input.Remaining() ? nLength : input.Remaining();
    input.Skip(nLength);
    return true;
}

bool CModelFile::Load(const char* szFile, SModelFileStream& stream)
{
    uint64_t nSize, nWriteTime;
    if (!GetFileInfo(szFile, &nSize, &nWriteTime) || nSize > INT32_MAX)
        return false;
    FILE* pFile = GameFOpen(szFile, "rb");
    if (!pFile)
        return false;
    m_aData.resize((size_t)nSize);
    m_aData.resize(fread(m_aData.data(), 1, m_aData.size(), pFile));
    fclose(pFile);
    stream.pData = m_aData.data();
    stream.nLength = (uint32)m_aData.size();
    return true;
}

bool CModelFile::SetError(uint32 nError, uint32 nDetail)
{
    if (!m_nError)
    {
        m_nError = nError;
        m_nDetail = nDetail;
    }
    return false;
}

bool CDffFile::LoadFile(const char* szFile)
{
    SModelFileStream stream;
    if (!Load(szFile, stream))
        return SetError(ERROR_TOO_SHORT);
    SModelFileChunk root;
    bool bRead = root.Read(stream);
    if (bRead && root.nType == CHUNK_UV_ANIMATION_DICTIONARY)
        bRead = root.Read(stream);
    if (!bRead || root.nType != CHUNK_CLUMP)
        return SetError(ERROR_NOT_A_CLUMP);
    return ReadChildren(root.stream);
}

bool CDffFile::ReadChildren(SModelFileStream& input)
{
    SModelFileChunk chunk;
    while (chunk.Read(input))
    {
        switch (chunk.nType)
        {
            case CHUNK_FRAME_LIST:
                if (m_bFrames)
                    return SetError(ERROR_FRAME_LISTS);
                m_Frames = chunk;
                m_bFrames = true;
                break;
            case CHUNK_GEOMETRY_LIST:
                if (m_bGeometryList)
                    return SetError(ERROR_GEOMETRY_LISTS);
                m_GeometryList = chunk;
                m_bGeometryList = true;
                break;
            case CHUNK_ATOMIC:
                if (m_bAtomic)
                    return SetError(ERROR_ATOMICS);
                m_bAtomic = true;
                break;
        }
    }
    return true;
}

bool CDffFile::VerifyFrameExtension(SModelFileStream& input)
{
    while (!input.bEnded)
    {
        const SChunkHeader header = {input.Read<uint32>(), input.Read<uint32>(), input.Read<uint32>()};
        // the game has 24 bytes for a name
        if (header.nType == CHUNK_FRAME_NAME && header.nLength >= 24)
            return false;
        input.Skip(header.nLength);
    }
    return true;
}

bool CDffFile::ReadFrames()
{
    if (!m_bFrames)
        return SetError(ERROR_FRAMES);
    SModelFileStream& input = m_Frames.stream;
    SChunkHeader header;
    input.Read(&header, sizeof(header));
    if (header.nType != CHUNK_STRUCT)
        return SetError(ERROR_STRUCTURE, 1);
    const uint32 nFrames = input.Read<uint32>();
    if (nFrames >= 256)
        return SetError(ERROR_FRAMES, nFrames);
    input.Read(nullptr, nFrames * 56);
    SModelFileChunk chunk;
    while (chunk.Read(input))
        if (chunk.nType == CHUNK_EXTENSION && chunk.stream.nLength > 0 && !VerifyFrameExtension(chunk.stream))
            return SetError(ERROR_FRAME_NAME);
    return true;
}

bool CDffFile::ReadGeometries()
{
    if (!m_bGeometryList)
        return SetError(ERROR_GEOMETRIES);
    SModelFileStream& input = m_GeometryList.stream;
    SChunkHeader header;
    input.Read(&header, sizeof(header));
    if (header.nType != CHUNK_STRUCT || header.nLength != 4)
        return SetError(ERROR_STRUCTURE);
    if (input.Read<uint32>() != 1)
        return SetError(ERROR_GEOMETRIES);
    SModelFileChunk chunk;
    if (chunk.Read(input) && chunk.nType == CHUNK_GEOMETRY)
    {
        chunk.stream.Read(&header, sizeof(header));
        if (header.nType == CHUNK_STRUCT)
            return ReadGeometry(chunk.stream, chunk.nVersion);
    }
    return true;
}

bool CDffFile::ReadGeometry(SModelFileStream& input, uint16 nVersion)
{
    enum
    {
        FLAG_TEXTURED = 0x4,
        FLAG_PRELIT = 0x8,
        FLAG_NORMALS = 0x10,
        FLAG_TEXTURED2 = 0x80,
    };
    const uint16 nFlags = input.Read<uint16>();
    input.Read<uint16>();            // the texture coordinates' sets
    const int32 nTriangles = input.Read<int32>();
    const int32 nVertices = input.Read<int32>();
    input.Read<int32>();            // the morph targets
    // older than 3.4: the ambient, specular and diffuse
    if ((uint16)((nVersion >> 6) + 0x300) < 0x340)
        input.Read(nullptr, 12);
    if (input.bEnded)
        return SetError(ERROR_TOO_SHORT);
    if (nTriangles < 0 || nTriangles > 100000)
        return SetError(ERROR_TRIANGLES);
    if (nVertices < 0 || nVertices > 200000)
        return SetError(ERROR_VERTICES);
    m_nVertices = nVertices;

    auto ReadArray = [&](uint32 nCount, uint32 nSize) {
        if (input.Remaining() < nCount * nSize)
            return SetError(ERROR_TOO_SHORT);
        input.Read(nullptr, nCount * nSize);
        return true;
    };
    if ((nFlags & FLAG_PRELIT) && !ReadArray(nVertices, 4))
        return false;
    if ((nFlags & (FLAG_TEXTURED | FLAG_TEXTURED2)) && !ReadArray(nVertices, 8))
        return false;
    if (!ReadArray(nTriangles, 8))
        return false;
    if (input.bEnded)
        return SetError(ERROR_TOO_SHORT);
    input.Read(nullptr, 16);            // the bounding sphere
    const uint32 bVertices = input.Read<uint32>();
    input.Read<uint32>();            // if there are normals, the flag is asked for them
    if (bVertices && !ReadArray(nVertices, 12))
        return false;
    if ((nFlags & FLAG_NORMALS) && !ReadArray(nVertices, 12))
        return false;
    return ReadMaterials(input) && ReadExtensions(input);
}

bool CDffFile::ReadMaterials(SModelFileStream& input)
{
    SModelFileChunk list;
    if (!list.Read(input) || list.nType != CHUNK_MATERIAL_LIST)
        return SetError(ERROR_NO_MATERIAL_LIST);
    SChunkHeader header;
    list.stream.Read(&header, sizeof(header));
    if (header.nType != CHUNK_STRUCT)
        return true;
    const int32 nMaterials = list.stream.Read<int32>();
    list.stream.Skip(header.nLength - 4);
    if (nMaterials <= 0 || nMaterials >= 256)
        return SetError(ERROR_MATERIALS);
    for (int32 i = 0; i < nMaterials; i++)
    {
        list.stream.Read(&header, sizeof(header));
        if (header.nType == CHUNK_MATERIAL && !ReadMaterial(list.stream))
            return false;
    }
    return true;
}

bool CDffFile::ReadMaterial(SModelFileStream& input)
{
    SChunkHeader header;
    input.Read(&header, sizeof(header));
    if (header.nType != CHUNK_STRUCT || header.nLength != 28)
        return SetError(ERROR_STRUCTURE, 9);
    input.Read(nullptr, 12);            // the flags, the colour and an unused field
    const uint32 nTextures = input.Read<uint32>();
    input.Read(nullptr, 12);            // the ambient, specular and diffuse
    if (nTextures > 2)
        return SetError(ERROR_TEXTURES, nTextures);
    for (uint32 i = 0; i < nTextures; i++)
    {
        input.Read(&header, sizeof(header));
        if (header.nType != CHUNK_TEXTURE)
            continue;
        input.Read(&header, sizeof(header));
        if (header.nType != CHUNK_STRUCT || header.nLength != 4)
            return SetError(ERROR_STRUCTURE, 4);
        input.Read<uint32>();            // the filtering
        // the name and the mask's
        for (uint32 nString = 0; nString < 2; nString++)
        {
            input.Read(&header, sizeof(header));
            if (header.nType != CHUNK_STRING || header.nLength > 32)
                return SetError(ERROR_STRUCTURE, 5 + nString);
            input.Read(nullptr, header.nLength);
        }
        input.Read(&header, sizeof(header));
        if (header.nLength)
        {
            if (header.nType != CHUNK_EXTENSION)
                return SetError(ERROR_STRUCTURE, 7);
            input.Skip(header.nLength);
        }
    }
    input.Read(&header, sizeof(header));
    if (header.nType != CHUNK_EXTENSION)
        return SetError(ERROR_STRUCTURE, 8);
    for (uint32 nRemaining = header.nLength; nRemaining;)
    {
        input.Read(&header, sizeof(header));
        nRemaining -= sizeof(header);
        switch (header.nType)
        {
            case CHUNK_REFLECTION_MATERIAL:
            case CHUNK_SPECULAR_MATERIAL:
            case CHUNK_MATERIAL_EFFECTS:
            case CHUNK_UV_ANIMATION:
                input.Skip(header.nLength);
                nRemaining -= header.nLength;
                break;
            default:
                return SetError(ERROR_UNKNOWN_EXTENSION, header.nType);
        }
    }
    return true;
}

bool CDffFile::ReadExtensions(SModelFileStream& input)
{
    SModelFileChunk extension;
    if (!extension.Read(input) || extension.nType != CHUNK_EXTENSION)
        return SetError(ERROR_NO_EXTENSION);
    SModelFileStream& stream = extension.stream;
    while (stream.Remaining() > sizeof(SChunkHeader))
    {
        SChunkHeader header;
        stream.Read(&header, sizeof(header));
        switch (header.nType)
        {
            case CHUNK_BIN_MESH:
            {
                stream.Read<uint32>();            // the flags
                const uint32 nMeshes = stream.Read<uint32>();
                stream.Read<uint32>();            // all the indices
                if (nMeshes >= 100000)
                    return SetError(ERROR_TRIANGLES);
                for (uint32 i = 0; i < nMeshes; i++)
                {
                    const uint32 nIndices = stream.Read<uint32>();
                    stream.Read<uint32>();            // the material
                    if (nIndices > stream.Remaining() / 4)
                        return SetError(ERROR_TOO_SHORT, CHUNK_BIN_MESH);
                    stream.Read(nullptr, nIndices * 4);
                }
                break;
            }
            case CHUNK_NIGHT_COLORS:
                if ((header.nLength - 4) >> 2 == m_nVertices)
                {
                    stream.Skip(4);
                    if (stream.Remaining() < m_nVertices * 4)
                        return SetError(ERROR_TOO_SHORT, CHUNK_NIGHT_COLORS);
                    stream.Read(nullptr, m_nVertices * 4);
                }
                break;
            case CHUNK_SKIN:
            {
                const uint32 nStart = stream.nPosition;
                if (!ReadSkin(stream) || header.nLength != stream.nPosition - nStart)
                    return SetError(ERROR_STRUCTURE, CHUNK_SKIN);
                break;
            }
            case CHUNK_BREAKABLE:
            case CHUNK_MORPH:
            case CHUNK_2D_EFFECT:
                stream.Skip(header.nLength);
                break;
            default:
                return SetError(ERROR_UNKNOWN_EXTENSION, header.nType);
        }
    }
    return true;
}

bool CDffFile::ReadSkin(SModelFileStream& input)
{
    if (!m_nVertices)
        return false;
    const uint8 nBones = input.Read<uint8>();
    const uint8 nUsedBones = input.Read<uint8>();
    input.Read<uint8>();            // the most weights of a vertex
    input.Read<uint8>();
    if (nBones >= 64 || nUsedBones > nBones)
        return false;
    input.Read(nullptr, nUsedBones);
    input.Read(nullptr, m_nVertices * 4);             // the indices
    input.Read(nullptr, m_nVertices * 16);            // the weights
    input.Read(nullptr, nBones * 64);                 // the matrices
    // no split skins
    const uint32 nBoneLimit = input.Read<uint32>();
    const uint32 nMeshes = input.Read<uint32>();
    const uint32 nRuns = input.Read<uint32>();
    return !nBoneLimit && !nMeshes && !nRuns;
}

bool CTxdFile::LoadFile(const char* szFile)
{
    SModelFileStream stream;
    if (!Load(szFile, stream))
        return SetError(ERROR_NOT_A_DICTIONARY);
    SModelFileChunk root;
    if (!root.Read(stream) || root.nType != CHUNK_TEXTURE_DICTIONARY)
        return SetError(ERROR_NOT_A_DICTIONARY);
    if (!ReadChildren(root.stream))
        return false;
    return m_nTextures == m_nParsed || SetError(ERROR_TEXTURE_COUNT);
}

bool CTxdFile::ReadChildren(SModelFileStream& input)
{
    SModelFileChunk chunk;
    while (chunk.Read(input))
    {
        if (chunk.nType == CHUNK_STRUCT && !m_bStructure)
        {
            m_bStructure = true;
            m_nTextures = chunk.stream.Read<uint16>();
        }
        else if (chunk.nType == CHUNK_TEXTURE_NATIVE && !ReadTexture(chunk.stream))
            return SetError(ERROR_TEXTURE_COUNT);
    }
    return true;
}

bool CTxdFile::ReadTexture(SModelFileStream& input)
{
    SChunkHeader header;
    input.Read(&header, sizeof(header));
    if (header.nType != CHUNK_STRUCT)
        return false;
    const uint32 nPlatform = input.Read<uint32>();
    // d3d8 and d3d9
    if (nPlatform != 8 && nPlatform != 9)
        return SetError(ERROR_TEXTURE_PLATFORM);
    input.Read<uint32>();            // the filtering
    // the name and the mask's
    for (int32 i = 0; i < 2; i++)
    {
        char szName[32];
        input.Read(szName, sizeof(szName));
        if (!memchr(szName, 0, sizeof(szName)))
            return SetError(ERROR_TEXTURE_NAME);
    }
    input.Read(nullptr, 8);            // the raster's and d3d's formats
    const uint16 nWidth = input.Read<uint16>();
    const uint16 nHeight = input.Read<uint16>();
    if (nWidth > 2048 || nHeight > 2048)
        return SetError(ERROR_TEXTURE_SIZE);
    m_nParsed++;
    return true;
}
