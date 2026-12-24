#pragma once

#include "../../Core/_types.h"

class BreakObject_c;
class CObject;

typedef struct
{
    char name[32];
} Name32_t;

// what BreakableStreamRead reads and copies
typedef struct
{
    uint32 version;
    uint16 numVerts;
    float* verts;
    float* texCoords;
    uint8* preLitCols;
    uint16 numTris;
    uint16* vtxIndices;
    uint16* groupId;
    uint16 numGroups;
    rw::Texture** pTexture;
    Name32_t* texNames;
    Name32_t* texMaskNames;
    float* matCols;
} BreakInfo_t;

typedef struct
{
    rw::V3d m_verts[3];
    rw::TexCoords m_texCoords[3];
    rw::RGBA m_col[3];
} BreakTri_t;

typedef struct
{
    rw::Matrix m_mat;
    rw::V3d m_vel;
    bool m_atRest;
    uint16 m_numTris;
    BreakTri_t* m_tris;
    rw::Texture* m_pTexture;
    uint8 m_restAxisId;
    float m_restHeight;
    float m_spinSpeed;
    rw::V3d m_spinAxis;
    int32 m_timer;
} BreakGroup_t;

class BreakObject_c
{
    bool m_smashed;
    bool m_active;
    bool m_produceSparks;
    bool m_drawLast;
    int32 m_numGroups;
    BreakGroup_t* m_groups;
    int32 m_age;
    float m_groundZ;
    rw::V3d m_groundNormal;
    friend class BreakManager_c;

public:
    BreakObject_c();
    ~BreakObject_c();
    bool Init(CObject* pObj, rw::V3d* vel, float error, int32 breakStyle);
    void Exit();
    void Update(float timeStep);
    void Render(bool renderAlphas);
    void DoCollision(BreakGroup_t* group, float timeStep);
    void DoCollisionResponse(BreakGroup_t* group, float timeStep, rw::V3d* groundNormal, float groundZ);
    void CalcGroupCenter(BreakGroup_t* group);
    void SetGroupData(rw::Matrix* objMat, rw::V3d* vel, float error);
    void SetBreakInfo(BreakInfo_t* pInfo, int32 breakStyle);
};

// BreakManager_c's slots: the objects breaking at once
#define MAX_BREAK_OBJECTS 64

class BreakManager_c
{
    BreakObject_c m_breakObjects[MAX_BREAK_OBJECTS];

public:
    BreakManager_c();
    ~BreakManager_c();
    bool Init();
    void Exit();
    void Update(float timeStep);
    void Render(bool renderAlphas);
    bool Add(CObject* pObject, rw::V3d* vel, float error, int32 breakStyle);

private:
    BreakObject_c* GetFirstFreeSlot();
};

// BreakManager_c::Add's breakStyle
#define BREAKSTYLE_GROUPS 0
#define BREAKSTYLE_SMASH 1

// BreakGroup_t::m_restAxisId, the group's matrix axis along its shortest extent
#define BREAK_REST_AXIS_RIGHT 0
#define BREAK_REST_AXIS_UP 1
#define BREAK_REST_AXIS_AT 2

extern BreakManager_c g_breakMan;

// the breakable object plugin (BreakObject.cpp)
rw::bool32 BreakablePluginAttach();
