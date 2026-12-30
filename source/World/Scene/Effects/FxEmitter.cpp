#include "FxEmitter.h"

#include "../../../Core/Console.h"
#include "../../../Core/General.h"
#include "../../../Core/Maths/Maths.h"
#include "../../../Core/Maths/Vector.h"
#include "../../../Core/Threading/JobManager.h"
#include "../../../Core/Timer.h"
#include "../../../Renderer/RwStuff/Setup.h"
#include "../../../Renderer/Sprite.h"
#include "../../Water/WaterLevel.h"
#include "../../Weather/Weather.h"
#include "../FrameView.h"
#include "Fx.h"
#include "FxManager.h"
#include "FxSystem.h"
#include "FxUtils.h"

#include <atomic>
#include <tracy/Tracy.hpp>
#include <unordered_map>

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

#define FX_DIV64(x) ((x) / FX_LOD_SCALE)

// a particle smaller than this at a distance of 1 is drawn with its texture's empty corners
static const float FX_OUTLINE_MIN_SIZE = 0.03f;

static CConVar<bool> s_softParticles("r_soft_particles", true, "Smoke, dust and splashes fade in where they meet the ground and the walls", CVAR_SAVE);
// soft particles: how deep a particle fades in where it meets what's behind it, by its size (half its width)
static const float FX_SOFT_DEPTH_SCALE = 0.5f;
// and at least and at most, in metres
static const float FX_SOFT_DEPTH_MIN = 0.1f;
static const float FX_SOFT_DEPTH_MAX = 1.0f;
// the beginnings of the names of the smoke's, dust's, fire's, steam's and splashes' textures, the ones that are soft
static const char* const FX_SOFT_TEXTURES[] = {"smoke",     "collisionsmoke", "bullethitsmoke", "cloudmasked", "fireball", "wjet",
                                               "gensplash", "boatsplash",     "splash_up",      "carsplash",   "cement"};
static const int32 FX_NUM_SOFT_TEXTURES = sizeof(FX_SOFT_TEXTURES) / sizeof(FX_SOFT_TEXTURES[0]);

// built from Renderer/shaders/vk/softparticle.vert and softparticle.frag by Renderer/shaders/gen.py
#include "../../../Renderer/shaders/vk/spv/softparticle_frag.spv.inc"
#include "../../../Renderer/shaders/vk/spv/softparticle_vert.spv.inc"
namespace rwsoft = rw::vk;

static rwsoft::Shader* s_pSoftShader;
static bool s_bSoftShaderTried;
static rw::Texture* s_pSoftDistance;
static std::atomic<bool> s_bSoftDistanceMade;

// the soft particles' shader and what's behind them for what's drawn until FxSoftEnd, false where they stay hard
static bool FxSoftBegin(rw::Camera* camPtr)
{
    if (!s_softParticles.Get() || camPtr != Scene.camera || !rw::vk::isCurrentCamera(camPtr))
        return false;
    if (rwsoft::inList() && !s_bSoftDistanceMade)
        return false;
    ZoneScopedN("FxSoftBegin");

    if (!s_bSoftShaderTried)
    {
        s_bSoftShaderTried = true;
        s_pSoftShader = rwsoft::Shader::create(softparticle_vert_spv, sizeof(softparticle_vert_spv), softparticle_frag_spv, sizeof(softparticle_frag_spv));
    }
    if (!s_pSoftDistance)
    {
        s_pSoftDistance = rw::Texture::create(NULL);
        if (!s_pSoftDistance)
            return false;
        s_pSoftDistance->setFilter(rw::Texture::NEAREST);
        s_pSoftDistance->setAddressU(rw::Texture::CLAMP);
        s_pSoftDistance->setAddressV(rw::Texture::CLAMP);
    }
    if (!s_pSoftShader)
        return false;

    // the frame's first soft prim makes it, after the opaque scene
    if (rwsoft::inList())
        rwsoft::later([] { s_pSoftDistance->raster = rwsoft::sceneDistance(); });
    else
    {
        rw::Raster* pRaster = rwsoft::sceneDistance();
        s_bSoftDistanceMade = pRaster != NULL;
        if (!pRaster)
            return false;
        s_pSoftDistance->raster = pRaster;
    }

    rwsoft::im3dOverrideShader = s_pSoftShader;
    rwsoft::setTexture(1, s_pSoftDistance);
    // optimisation: their textures are small and blurred over the screen, a colour for 2x2 pixels does. their edges and what
    // hides them stay as fine
    rwsoft::setCoarseShading(TRUE);
    return true;
}

bool FxEmitterBP_c::HasSoftParticles()
{
    return m_numDrawn != 0 && m_isSoft && m_alphaOn && g_blendFunctions[m_srcBlendId] == rw::BLENDSRCALPHA;
}

static void FxSoftEnd()
{
    rwsoft::setCoarseShading(FALSE);
    rwsoft::im3dOverrideShader = NULL;
    rwsoft::setTexture(1, NULL);
    // the raster is librw's, lent for the draws: librw's shutdown destroys the textures left, it mustn't take it
    rwsoft::later([] { s_pSoftDistance->raster = NULL; });
}

// optimisation: the driver compiles the pipelines and the images are made at the first soft particles, that's 10 to 30 ms in
// the middle of the game. the first frame drawn makes them instead
void FxEmitterBP_c::WarmUpSoft(rw::Camera* camPtr)
{
    if (s_bSoftDistanceMade)
        return;
    rwsoft::later([camPtr] {
        if (FxSoftBegin(camPtr))
            FxSoftEnd();
    });
}

// the triangles held back to be drawn at once. the main thread's and a worker's: the particles are drawn by a worker while the
// main thread draws the broken objects
struct FxTriangles_t
{
    rw::RWDEVICE::Im3DVertex m_aVertices[TEMPBUFFERVERTSIZE];
    rw::RWDEVICE::Im3DVertex* m_pVertex;
    rw::Matrix* m_pMatrix;
    rw::Raster* m_pRaster;
    uint32 m_nFlags;
    int32 m_nNumTris;
    int32 m_nNumVertices;
    // how deep the particles RenderAddTri adds fade in, in their normals' x: 0 for not at all
    float m_fSoftDepth;
};

static FxTriangles_t s_aTriangles[2];

static FxTriangles_t& GetTriangles()
{
    return s_aTriangles[CJobManager::GetThreadIndex() > 0 ? 1 : 0];
}

void RenderBegin(rw::Raster* pRaster, rw::Matrix* pMatrix, uint32 rwFlags)
{
    FxTriangles_t& tris = GetTriangles();
    void* currRaster;

    tris.m_pRaster = pRaster;
    tris.m_pMatrix = pMatrix;
    tris.m_nFlags = rwFlags;

    tris.m_nNumTris = 0;
    tris.m_nNumVertices = 0;

    tris.m_pVertex = tris.m_aVertices;

    currRaster = (rw::Raster*)rw::GetRenderStatePtr(rw::TEXTURERASTER);

    if (currRaster != pRaster)
        rw::SetRenderStatePtr(rw::TEXTURERASTER, pRaster);
}

void RenderAddTri(float x1, float y1, float z1, float x2, float y2, float z2, float x3, float y3, float z3, float u1, float v1, float u2, float v2, float u3, float v3, int32 r1,
                  int32 g1, int32 b1, int32 a1, int32 r2, int32 g2, int32 b2, int32 a2, int32 r3, int32 g3, int32 b3, int32 a3)
{
    FxTriangles_t& tris = GetTriangles();
    tris.m_pVertex->setX(x1);
    tris.m_pVertex->setY(y1);
    tris.m_pVertex->setZ(z1);
    tris.m_pVertex->setNormalX(tris.m_fSoftDepth);
    tris.m_pVertex->setColor(r1, g1, b1, a1);
    tris.m_pVertex++;
    tris.m_nNumVertices++;

    tris.m_pVertex->setX(x2);
    tris.m_pVertex->setY(y2);
    tris.m_pVertex->setZ(z2);
    tris.m_pVertex->setNormalX(tris.m_fSoftDepth);
    tris.m_pVertex->setColor(r2, g2, b2, a2);
    tris.m_pVertex++;
    tris.m_nNumVertices++;

    tris.m_pVertex->setX(x3);
    tris.m_pVertex->setY(y3);
    tris.m_pVertex->setZ(z3);
    tris.m_pVertex->setNormalX(tris.m_fSoftDepth);
    tris.m_pVertex->setColor(r3, g3, b3, a3);
    tris.m_pVertex++;
    tris.m_nNumVertices++;

    if (tris.m_pRaster)
    {
        tris.m_pVertex[-3].setU(u1);
        tris.m_pVertex[-3].setV(v1);
        tris.m_pVertex[-2].setU(u2);
        tris.m_pVertex[-2].setV(v2);
        tris.m_pVertex[-1].setU(u3);
        tris.m_pVertex[-1].setV(v3);
    }

    tris.m_nNumTris++;

    if (tris.m_nNumVertices >= TEMPBUFFERVERTSIZE - 3 || tris.m_nNumTris >= 4095)
    {
        rw::im3d::Transform(tris.m_aVertices, tris.m_nNumTris * 3, tris.m_pMatrix, tris.m_nFlags);
        {
            rw::im3d::RenderPrimitive(rw::PRIMTYPETRILIST);
            rw::im3d::End();
        }

        tris.m_nNumTris = 0;
        tris.m_nNumVertices = 0;

        tris.m_pVertex = tris.m_aVertices;
    }
}

void RenderEnd()
{
    FxTriangles_t& tris = GetTriangles();
    if (tris.m_nNumTris)
    {
        ZoneScopedN("fx RenderEnd");
        rw::im3d::Transform(tris.m_aVertices, tris.m_nNumTris * 3, tris.m_pMatrix, tris.m_nFlags);
        {
            rw::im3d::RenderPrimitive(rw::PRIMTYPETRILIST);
            rw::im3d::End();
        }

        tris.m_nNumTris = 0;
        tris.m_nNumVertices = 0;

        tris.m_pVertex = tris.m_aVertices;
    }
}

// optimisation: the part of a texture that shows, most have empty corners the gpu blends for nothing. a convex shape in the
// quad's texture coordinates, with no corners for all of the quad
struct FxOutline_t
{
    int32 numCorners;
    rw::V2d corners[12];
};

static std::unordered_map<rw::Raster*, FxOutline_t> s_outlines;

// leaves what's within x * dirX + y * dirY <= limit
static void CutOutline(FxOutline_t* pOutline, float dirX, float dirY, float limit)
{
    FxOutline_t cut;
    cut.numCorners = 0;
    for (int32 i = 0; i < pOutline->numCorners; i++)
    {
        const rw::V2d a = pOutline->corners[i], b = pOutline->corners[(i + 1) % pOutline->numCorners];
        const float distA = a.x * dirX + a.y * dirY - limit, distB = b.x * dirX + b.y * dirY - limit;
        if (distA <= 0.0f)
            cut.corners[cut.numCorners++] = a;
        if ((distA < 0.0f && distB > 0.0f) || (distA > 0.0f && distB < 0.0f))
        {
            const float t = distA / (distA - distB);
            cut.corners[cut.numCorners++] = {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
        }
    }
    *pOutline = cut;
}

void AddFxOutline(rw::Texture* pTexture)
{
    // the smaller levels of a mipmapped one spread its edge
    const int32 MIPMAPPED_MARGIN = 4;

    rw::Raster* pRaster = pTexture ? pTexture->raster : NULL;
    if (!pRaster || s_outlines.count(pRaster))
        return;
    FxOutline_t& outline = s_outlines[pRaster];
    outline.numCorners = 0;
    if ((pRaster->format & 0xF00) != rw::Raster::C8888 || pRaster->depth != 32)
        return;
    const uint8* pPixels = pRaster->lock(0, rw::Raster::LOCKREAD);
    if (!pPixels)
        return;

    // how far what shows goes each way, with the filter's texel
    static const float DIRS[8][2] = {{1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}, {-1.0f, 1.0f}, {-1.0f, 0.0f}, {-1.0f, -1.0f}, {0.0f, -1.0f}, {1.0f, -1.0f}};
    const int32 width = pRaster->width, height = pRaster->height;
    const float margin = pRaster->getNumLevels() > 1 ? MIPMAPPED_MARGIN : 1;
    float limits[8];
    for (float& limit : limits)
        limit = -2.0f;
    for (int32 y = 0; y < height; y++)
    {
        for (int32 x = 0; x < width; x++)
        {
            if (pPixels[y * pRaster->stride + x * 4 + 3] == 0)
                continue;
            // the last row first
            const float left = CMaths::Max((x - margin) / width, 0.0f), right = CMaths::Min((x + 1 + margin) / width, 1.0f);
            const float top = CMaths::Max((height - 1 - y - margin) / height, 0.0f), bottom = CMaths::Min((height - y + margin) / height, 1.0f);
            for (int32 i = 0; i < 8; i++)
                limits[i] = CMaths::Max(limits[i], (DIRS[i][0] > 0.0f ? right : left) * DIRS[i][0] + (DIRS[i][1] > 0.0f ? bottom : top) * DIRS[i][1]);
        }
    }
    pRaster->unlock(0);
    if (limits[0] < 0.0f)
        return;

    outline = {4, {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}}};
    for (int32 i = 0; i < 8; i++)
        CutOutline(&outline, DIRS[i][0], DIRS[i][1], limits[i]);
    if (outline.numCorners < 3)
        outline.numCorners = 0;
}

static const FxOutline_t* FindOutline(rw::Raster* pRaster)
{
    auto it = s_outlines.find(pRaster);
    return it != s_outlines.end() && it->second.numCorners ? &it->second : NULL;
}

// all of it, or the outline
static void RenderAddQuad(const rw::V3d& topLeft, const rw::V3d& topRight, const rw::V3d& bottomRight, const rw::V3d& bottomLeft, const rw::RGBA& colour,
                          const FxOutline_t* pOutline)
{
    static const FxOutline_t s_quad = {4, {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}}};
    if (!pOutline)
        pOutline = &s_quad;

    const rw::V3d across = rw::sub(topRight, topLeft), down = rw::sub(bottomLeft, topLeft);
    rw::V3d corners[12];
    for (int32 i = 0; i < pOutline->numCorners; i++)
        corners[i] = rw::add(topLeft, rw::add(rw::scale(across, pOutline->corners[i].x), rw::scale(down, pOutline->corners[i].y)));
    for (int32 i = 2; i < pOutline->numCorners; i++)
    {
        const rw::V3d &a = corners[0], &b = corners[i - 1], &c = corners[i];
        const rw::V2d &uvA = pOutline->corners[0], &uvB = pOutline->corners[i - 1], &uvC = pOutline->corners[i];
        RenderAddTri(a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z, uvA.x, uvA.y, uvB.x, uvB.y, uvC.x, uvC.y, colour.red, colour.green, colour.blue, colour.alpha, colour.red,
                     colour.green, colour.blue, colour.alpha, colour.red, colour.green, colour.blue, colour.alpha);
    }
}

// optimisation: an additive prim's quad held back to be drawn with the others of its texture
struct FxBatchedQuad_t
{
    rw::Raster* raster;
    rw::V3d topLeft;
    rw::V3d bottomRight;
    rw::V3d topRight;
    rw::V3d bottomLeft;
    rw::RGBA colour;
    float softDepth;
    // what little it covers isn't worth more corners
    bool isSmall;
};

// a prim's list can't hold more than all the particles there are
static FxBatchedQuad_t s_batchedQuads[FX_NUM_EMITTER_PARTICLES];

static void RenderBatchedQuads(int32 numQuads)
{
    rw::Raster* rasters[FX_NUM_PRIM_TEXTURES];
    int32 numRasters = 0;

    for (int32 i = 0; i < numQuads; i++)
    {
        int32 r = 0;
        while (r < numRasters && rasters[r] != s_batchedQuads[i].raster)
            r++;

        if (r == numRasters && numRasters < FX_NUM_PRIM_TEXTURES)
            rasters[numRasters++] = s_batchedQuads[i].raster;
    }

    for (int32 r = 0; r < numRasters; r++)
    {
        RenderBegin(rasters[r], NULL, rw::im3d::VERTEXUV);
        const FxOutline_t* pOutline = FindOutline(rasters[r]);

        for (int32 i = 0; i < numQuads; i++)
        {
            FxBatchedQuad_t* quad = &s_batchedQuads[i];
            if (quad->raster != rasters[r])
                continue;

            GetTriangles().m_fSoftDepth = quad->softDepth;

            RenderAddQuad(quad->topLeft, quad->topRight, quad->bottomRight, quad->bottomLeft, quad->colour, quad->isSmall ? NULL : pOutline);
        }

        RenderEnd();
    }
}

void RotateVecIntoVec(rw::V3d* vecRes, rw::V3d* vec, rw::V3d* vecAlign)
{
    rw::V3d vecTest;
    rw::V3d vecOrth1, vecOrth2;

    vecTest.x = 0.4243f;
    vecTest.y = 0.5657f;
    vecTest.z = 0.7071f;

    vecOrth1 = rw::cross(*vecAlign, vecTest);
    V3dNormalize(&vecOrth1, &vecOrth1);
    vecOrth2 = rw::cross(*vecAlign, vecOrth1);

    rw::Matrix* pMat = g_fxMan.FxRwMatrixCreate();

    pMat->right.x = vecOrth1.x;
    pMat->right.y = vecOrth1.y;
    pMat->right.z = vecOrth1.z;

    pMat->up.x = vecAlign->x;
    pMat->up.y = vecAlign->y;
    pMat->up.z = vecAlign->z;

    pMat->at.x = vecOrth2.x;
    pMat->at.y = vecOrth2.y;
    pMat->at.z = vecOrth2.z;

    pMat->pos.x = 0.0f;
    pMat->pos.y = 0.0f;
    pMat->pos.z = 0.0f;

    pMat->update();

    rw::V3d::transformVectors(vecRes, vec, 1, pMat);

    g_fxMan.FxRwMatrixDestroy(pMat);
}

void* FxEmitterPrt_c::operator new[](size_t nSize)
{
    return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
}

FxEmitterBP_c::FxEmitterBP_c()
{
    m_type = FX_PRIM_EMITTER;
    m_isSoft = false;
    m_firstDrawn = 0;
    m_numDrawn = 0;
}

FxEmitterBP_c::~FxEmitterBP_c() {}

void* FxEmitterBP_c::operator new(size_t nSize)
{
    return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
}

FxPrim_c* FxEmitterBP_c::CreateInstance()
{
    FxEmitter_c* fxPrimPtr = new FxEmitter_c;
    return fxPrimPtr;
}

int32 FxEmitterBP_c::Update(float deltaTime)
{
    int32 numParticles;

    if ((numParticles = m_particleList.GetNumItems()) == 0)
    {
        return numParticles;
    }

    FxEmitterPrt_c* prtPtr = (FxEmitterPrt_c*)m_particleList.GetHead();
    while (prtPtr)
    {
        if (prtPtr->m_fxSysPtr->m_killStatus == FX_KILLED)
            prtPtr->m_fxSysPtr->m_killStatus = FX_KILL;

        if (prtPtr->m_fxSysPtr->m_playStatus != FX_PAUSED)
        {
            if (UpdateParticle(deltaTime, prtPtr))
            {
                FxEmitterPrt_c* nextPrtPtr = (FxEmitterPrt_c*)m_particleList.GetNext(prtPtr);

                m_particleList.RemoveItem(prtPtr);

                g_fxMan.ReturnParticle(prtPtr);

                prtPtr = nextPrtPtr;
            }
            else
            {
                prtPtr = (FxEmitterPrt_c*)m_particleList.GetNext(prtPtr);
            }
        }
        else
        {
            prtPtr = (FxEmitterPrt_c*)m_particleList.GetNext(prtPtr);
        }
    }

    return numParticles;
}

struct FxDrawnPrt_t
{
    FxEmitterPrt_c prt;
    rw::V3d pos;            // in the world
    float systemTime;
    float systemLength;
};
static std::vector<FxDrawnPrt_t> s_aDrawnParticles;

void FxEmitterBP_c::ClearDrawn()
{
    s_aDrawnParticles.clear();
}

void FxEmitterBP_c::BeforeRender()
{
    m_firstDrawn = (int32)s_aDrawnParticles.size();
    const bool hasSmoke = !m_hasHeatHazeFxInfo && IsFxInfoPresent(FX_INFO_SMOKE_DATA);

    for (FxEmitterPrt_c* prtPtr = (FxEmitterPrt_c*)m_particleList.GetHead(); prtPtr; prtPtr = (FxEmitterPrt_c*)m_particleList.GetNext(prtPtr))
    {
        const FxSystem_c* fxSysPtr = prtPtr->m_fxSysPtr;
        if (hasSmoke)
        {
            RenderInfo_t renderInfo;
            m_fxInfoMan.ProcessRenderInfo(fxSysPtr->m_currTime, prtPtr->m_currLife / prtPtr->m_life, 0.0f, fxSysPtr->m_bpPtr->m_length, false, &renderInfo);

            // a chance by the frame's step, every drawn frame made the smoke as thick as the frame rate (and kept it coming
            // while paused)
            if (renderInfo.smokeType > -1 && (rand() % 10000) * 0.0001f < (g_view.timeStep / TIMER_STEP_AT_30FPS))
            {
                float bright = CGeneral::GetRandomNumberInRange(-renderInfo.smokeBright, renderInfo.smokeBright) / 255.0f;

                FxPrtMult_c fxMults;
                fxMults.m_red = MIN(1.0f, renderInfo.smokeRed / 255.0f + bright);
                fxMults.m_red = MAX(0.0f, fxMults.m_red);
                fxMults.m_green = MIN(1.0f, renderInfo.smokeGreen / 255.0f + bright);
                fxMults.m_green = MAX(0.0f, fxMults.m_green);
                fxMults.m_blue = MIN(1.0f, renderInfo.smokeBlue / 255.0f + bright);
                fxMults.m_blue = MAX(0.0f, fxMults.m_blue);
                fxMults.m_alpha = renderInfo.smokeAlpha / 255.0f;
                fxMults.m_size = renderInfo.smokeSize;
                fxMults.m_rot = 1.0f;
                fxMults.m_life = renderInfo.smokeTime;

                CVector pos = prtPtr->m_pos;
                CVector vel(0.0f, 0.0f, 0.0f);
                g_fx.m_fxSysSmokeHuge->AddParticle(&pos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
            }
        }

        if (prtPtr->m_zRot != FX_PRT_NO_ZROT)
        {
            prtPtr->m_currRot = prtPtr->m_zRot * 2.0f;
        }

        // fmod, stepping by 360 never ended for a huge or infinite angle
        prtPtr->m_currRot = fmodf(prtPtr->m_currRot, 360.0f);
        if (prtPtr->m_currRot < 0.0f)
            prtPtr->m_currRot += 360.0f;
        if (!(prtPtr->m_currRot < 360.0f))
            prtPtr->m_currRot = 0.0f;

        FxDrawnPrt_t& drawn = s_aDrawnParticles.emplace_back();
        drawn.prt = *prtPtr;
        drawn.prt.m_fxSysPtr = NULL;
        drawn.systemTime = fxSysPtr->m_currTime;
        drawn.systemLength = fxSysPtr->m_bpPtr->m_length;
        if (prtPtr->m_localToSystem)
        {
            rw::Matrix sysMat;
            prtPtr->m_fxSysPtr->GetCompositeMatrix(&sysMat);
            rw::V3d::transformPoints(&drawn.pos, &prtPtr->m_pos, 1, &sysMat);
            // what is drawn along its way turns with the system
            rw::V3d::transformVectors(&drawn.prt.m_vel, &prtPtr->m_vel, 1, &sysMat);
        }
        else
        {
            drawn.pos = prtPtr->m_pos;
        }
    }
    m_numDrawn = (int32)s_aDrawnParticles.size() - m_firstDrawn;
}

void FxEmitterBP_c::Render(rw::Camera* camPtr, uint32 txdHashKey, float brightness, bool doHeatHaze)
{
    // optimisation: most prims have no particles, and the load already looked for heat haze
    if (m_numDrawn == 0)
    {
        return;
    }

    bool hasHeatHazeInfo = m_hasHeatHazeFxInfo;

    if (doHeatHaze)
    {
        if (m_hasHeatHazeFxInfo)
        {
            RenderHeatHaze(camPtr, txdHashKey, brightness);
        }

        return;
    }

    if (hasHeatHazeInfo)
    {
        g_fxMan.m_foundHeatHazeInfo = true;
        return;
    }

    static uint16 axisVertexIndices[4];
    rw::V3d prtUp, prtRight, prtAt;
    rw::Raster* pRaster = m_texturePtr->raster;
    rw::Raster* pNewRaster;

    rw::SetRenderState(rw::VERTEXALPHA, m_alphaOn);
    if (m_alphaOn)
    {
        rw::SetRenderState(rw::SRCBLEND, g_blendFunctions[m_srcBlendId]);
        rw::SetRenderState(rw::DESTBLEND, g_blendFunctions[m_dstBlendId]);
    }
    else
    {
        rw::SetRenderState(rw::SRCBLEND, g_blendFunctions[1]);
        rw::SetRenderState(rw::DESTBLEND, g_blendFunctions[0]);
    }

    // optimisation: blending by source alpha onto the frame or adding to it, a quad of alpha 0 changes nothing
    bool skipClearQuads = m_alphaOn && g_blendFunctions[m_srcBlendId] == rw::BLENDSRCALPHA &&
                          (g_blendFunctions[m_dstBlendId] == rw::BLENDONE || g_blendFunctions[m_dstBlendId] == rw::BLENDINVSRCALPHA);
    // optimisation: adding to the frame doesn't depend on the order, so an animated prim's quads are drawn by texture
    // instead of a draw at each texture change
    bool batchByTexture = m_texturePtr2 && m_alphaOn && g_blendFunctions[m_srcBlendId] == rw::BLENDSRCALPHA && g_blendFunctions[m_dstBlendId] == rw::BLENDONE;
    int32 numBatchedQuads = 0;

    // soft particles, of the blends that fade with the alpha
    bool soft = HasSoftParticles() && FxSoftBegin(camPtr);
    GetTriangles().m_fSoftDepth = 0.0f;

    RenderBegin(pRaster, NULL, rw::im3d::VERTEXUV);
    const FxOutline_t* pOutline = skipClearQuads ? FindOutline(pRaster) : NULL;

    rw::Matrix* camMat = (&camPtr->getFrame()->matrix);

    for (int32 i = m_firstDrawn; i < m_firstDrawn + m_numDrawn; i++)
    {
        const FxEmitterPrt_c* prtPtr = &s_aDrawnParticles[i].prt;
        const rw::V3d prtPos = s_aDrawnParticles[i].pos;

        RenderInfo_t renderInfo;
        m_fxInfoMan.ProcessRenderInfo(s_aDrawnParticles[i].systemTime, prtPtr->m_currLife / prtPtr->m_life, 0.0f, s_aDrawnParticles[i].systemLength, false, &renderInfo);

        rw::Matrix prtMat;
        prtMat.setIdentity();

        rw::V3d prevToCurrVec;

        if (renderInfo.trailId > FX_TRAIL_NONE)
        {
            if (renderInfo.trailId == FX_TRAIL_CAMERA_RELATIVE)
            {
                CVector vecCurrOffset = CVector(prtPtr->m_pos) - *(CVector*)&camMat->pos;
                CVector vecPos = prtPtr->m_pos;
                CVector vecPrevOffset = vecPos - CVector(prtPtr->m_vel) * (g_view.timeStep / TIMER_STEPS_PER_SECOND);
                vecPrevOffset -= g_view.vecCamOld;

                prevToCurrVec = (vecCurrOffset - vecPrevOffset) * renderInfo.trailTime;
            }
            else
            {
                rw::V3d prevPos = prtPtr->m_pos;
                prevPos.x -= prtPtr->m_vel.x * renderInfo.trailTime;
                prevPos.y -= prtPtr->m_vel.y * renderInfo.trailTime;
                prevPos.z -= prtPtr->m_vel.z * renderInfo.trailTime;

                prevToCurrVec = rw::sub(prtPtr->m_pos, prevPos);
            }

            prtUp = prevToCurrVec;

            if (prtUp.x == 0.0f && prtUp.y == 0.0f && prtUp.z == 0.0f)
            {
                prtUp.z = 1.0f;
            }
            else
            {
                V3dNormalize(&prtUp, &prtUp);
            }

            rw::V3d camToPrt;
            camToPrt = rw::sub(prtPtr->m_pos, camMat->pos);
            V3dNormalize(&camToPrt, &camToPrt);
            prtRight = rw::cross(prtUp, camToPrt);
            prtAt = rw::cross(prtUp, prtRight);

            prtMat.right = prtRight;
            prtMat.up = prtUp;
            prtMat.at = prtAt;
        }
        else if (renderInfo.hasDir)
        {
            if (renderInfo.useVel)
            {
                prtUp = prtPtr->m_vel;

                if (prtUp.x == 0.0f && prtUp.y == 0.0f && prtUp.z == 0.0f)
                {
                    prtUp.z = 1.0f;
                }
            }
            else
            {
                prtUp.x = renderInfo.dirVec.x;
                prtUp.y = renderInfo.dirVec.y;
                prtUp.z = renderInfo.dirVec.z;
            }

            V3dNormalize(&prtUp, &prtUp);

            rw::V3d camToPrt;
            camToPrt = rw::sub(prtPos, camMat->pos);
            V3dNormalize(&camToPrt, &camToPrt);
            prtRight = rw::cross(prtUp, camToPrt);
            prtAt = rw::cross(prtUp, prtRight);

            prtMat.right = prtRight;
            prtMat.up = prtUp;
            prtMat.at = prtAt;
        }
        else if (renderInfo.isFlat)
        {
            prtMat = renderInfo.flatMat;
            prtAt = renderInfo.flatMat.at;
        }
        else
        {
            prtMat = *camMat;
            prtAt = camMat->at;
        }

        if (prtPtr->m_currRot > 0.0f)
        {
            RotateVecAboutVec(&prtRight, &prtMat.right, &prtAt, prtPtr->m_currRot * (3.14159f / 180.0f));
            prtUp = rw::cross(prtAt, prtRight);
        }
        else
        {
            prtRight = prtMat.right;
            prtUp = prtMat.up;
        }

        renderInfo.size.x = renderInfo.size.x + (prtPtr->m_randR / FX_PRT_MULT_SCALE - 0.5f) * renderInfo.sizeBias.x;
        renderInfo.size.y = renderInfo.size.y + (prtPtr->m_randG / FX_PRT_MULT_SCALE - 0.5f) * renderInfo.sizeBias.y;

        if (prtPtr->m_multSize < FX_PRT_MULT_ONE)
        {
            renderInfo.size.x = renderInfo.size.x * (prtPtr->m_multSize / FX_PRT_MULT_SCALE);
            renderInfo.size.y = renderInfo.size.y * (prtPtr->m_multSize / FX_PRT_MULT_SCALE);
        }

        if (soft)
            GetTriangles().m_fSoftDepth = CMaths::Clamp(CMaths::Max(renderInfo.size.x, renderInfo.size.y) * FX_SOFT_DEPTH_SCALE, FX_SOFT_DEPTH_MIN, FX_SOFT_DEPTH_MAX);

        float red = renderInfo.colour.red;
        float green = renderInfo.colour.green;
        float blue = renderInfo.colour.blue;
        float alpha = renderInfo.colour.alpha;

        if (renderInfo.colId == FX_COLOUR_RANGE)
        {
            red = (renderInfo.colour2.red - red) * (prtPtr->m_randR / FX_PRT_MULT_SCALE) + red;
            green = (renderInfo.colour2.green - green) * (prtPtr->m_randG / FX_PRT_MULT_SCALE) + green;
            blue = (renderInfo.colour2.blue - blue) * (prtPtr->m_randB / FX_PRT_MULT_SCALE) + blue;
        }
        else if (renderInfo.colId == FX_COLOUR_BRIGHT)
        {
            float rand = prtPtr->m_randR / 128.0f - 1.0f;
            float offset = rand * renderInfo.colour2.alpha;
            red += offset;
            green += offset;
            blue += offset;

            if (0.0f > red)
            {
                red = 0.0f;
            }
            if (0.0f > green)
            {
                green = 0.0f;
            }
            if (0.0f > blue)
            {
                blue = 0.0f;
            }
            if (255.0f < red)
            {
                red = 255.0f;
            }
            if (255.0f < green)
            {
                green = 255.0f;
            }
            if (255.0f < blue)
            {
                blue = 255.0f;
            }
        }

        if (prtPtr->m_multR < FX_PRT_MULT_ONE)
        {
            red = (prtPtr->m_multR / FX_PRT_MULT_SCALE) * red;
        }

        if (prtPtr->m_multG < FX_PRT_MULT_ONE)
        {
            green = (prtPtr->m_multG / FX_PRT_MULT_SCALE) * green;
        }

        if (prtPtr->m_multB < FX_PRT_MULT_ONE)
        {
            blue = (prtPtr->m_multB / FX_PRT_MULT_SCALE) * blue;
        }

        if (prtPtr->m_multA < FX_PRT_MULT_ONE)
        {
            alpha = (prtPtr->m_multA / FX_PRT_MULT_SCALE) * alpha;
        }

        if (renderInfo.isSelfLit)
        {
            renderInfo.colour.red = red;
            renderInfo.colour.green = green;
            renderInfo.colour.blue = blue;
        }
        else
        {
            // per particle, it used to carry over into the next ones
            float prtBrightness = brightness;
            if (prtPtr->m_brightness <= FX_PRT_FULL_BRIGHTNESS)
            {
                prtBrightness = prtPtr->m_brightness * 0.01f;
            }

            renderInfo.colour.red = red * prtBrightness;
            renderInfo.colour.green = green * prtBrightness;
            renderInfo.colour.blue = blue * prtBrightness;
        }

        renderInfo.colour.alpha = alpha;

        if (skipClearQuads && renderInfo.colour.alpha == 0)
            continue;

        if (renderInfo.hasAnimTextures)
        {
            if (renderInfo.currTexId == 1)
            {
                pNewRaster = m_texturePtr->raster;
            }
            else if (renderInfo.currTexId == 2)
            {
                if (m_texturePtr2)
                    pNewRaster = m_texturePtr2->raster;
                else
                    pNewRaster = m_texturePtr->raster;
            }
            else if (renderInfo.currTexId == 3)
            {
                if (m_texturePtr3)
                    pNewRaster = m_texturePtr3->raster;
                else
                    pNewRaster = m_texturePtr->raster;
            }
            else if (renderInfo.currTexId == 4)
            {
                if (m_texturePtr4)
                    pNewRaster = m_texturePtr4->raster;
                else
                    pNewRaster = m_texturePtr->raster;
            }
            else
            {
                pNewRaster = m_texturePtr->raster;
            }
        }
        else
        {
            pNewRaster = m_texturePtr->raster;
        }

        if (!batchByTexture && pRaster != pNewRaster)
        {
            RenderEnd();
            pRaster = pNewRaster;
            RenderBegin(pNewRaster, NULL, rw::im3d::VERTEXUV);
            pOutline = skipClearQuads ? FindOutline(pRaster) : NULL;
        }

        if (renderInfo.trailId > FX_TRAIL_NONE)
        {
            float distToPrev = rw::length(prevToCurrVec);
            renderInfo.spriteRect.x = distToPrev;
            renderInfo.spriteRect.y = 0.0f;
        }

        rw::V3d left, right, top, bottom;
        top = rw::scale(prtUp, renderInfo.size.y * renderInfo.spriteRect.x);
        bottom = rw::scale(prtUp, renderInfo.size.y * renderInfo.spriteRect.y);
        left = rw::scale(prtRight, renderInfo.size.x * renderInfo.spriteRect.z);
        right = rw::scale(prtRight, renderInfo.size.x * renderInfo.spriteRect.w);

        const rw::V3d topLeft = rw::add(prtPos, rw::add(top, left)), topRight = rw::add(prtPos, rw::add(top, right));
        const rw::V3d bottomRight = rw::add(prtPos, rw::add(bottom, right)), bottomLeft = rw::add(prtPos, rw::add(bottom, left));
        const bool isSmall = CMaths::Max(renderInfo.size.x, renderInfo.size.y) < rw::length(rw::sub(prtPos, camMat->pos)) * FX_OUTLINE_MIN_SIZE;

        if (batchByTexture)
        {
            if (numBatchedQuads == FX_NUM_EMITTER_PARTICLES)
            {
                RenderBatchedQuads(numBatchedQuads);
                numBatchedQuads = 0;
            }

            FxBatchedQuad_t* quad = &s_batchedQuads[numBatchedQuads++];
            quad->raster = pNewRaster;
            quad->topLeft = topLeft;
            quad->bottomRight = bottomRight;
            quad->topRight = topRight;
            quad->bottomLeft = bottomLeft;
            quad->colour = renderInfo.colour;
            quad->softDepth = GetTriangles().m_fSoftDepth;
            quad->isSmall = isSmall;

            continue;
        }

        RenderAddQuad(topLeft, topRight, bottomRight, bottomLeft, renderInfo.colour, isSmall ? NULL : pOutline);
    }

    RenderEnd();

    if (batchByTexture)
        RenderBatchedQuads(numBatchedQuads);

    if (soft)
        FxSoftEnd();
    GetTriangles().m_fSoftDepth = 0.0f;
}

void FxEmitterBP_c::RenderHeatHaze(rw::Camera* camPtr, uint32 txdHashKey, float brightness)
{
    ZoneScopedN("FxEmitterBP_c::RenderHeatHaze");
    if (m_numDrawn == 0)
    {
        return;
    }

    static uint16 axisVertexIndices[4];
    rw::V3d prtUp, prtRight, prtAt;
    rw::Raster* pRaster = m_texturePtr->raster;
    rw::Raster* pNewRaster;

    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);

    RenderBegin(pRaster, NULL, rw::im3d::VERTEXUV);

    rw::Matrix* camMat = (&camPtr->getFrame()->matrix);

    for (int32 i = m_firstDrawn; i < m_firstDrawn + m_numDrawn; i++)
    {
        const FxEmitterPrt_c* prtPtr = &s_aDrawnParticles[i].prt;
        const rw::V3d prtPos = s_aDrawnParticles[i].pos;

        RenderInfo_t renderInfo;
        m_fxInfoMan.ProcessRenderInfo(s_aDrawnParticles[i].systemTime, prtPtr->m_currLife / prtPtr->m_life, 0.0f, s_aDrawnParticles[i].systemLength, false, &renderInfo);

        rw::Matrix prtMat;
        prtMat.setIdentity();

        if (renderInfo.hasDir)
        {
            if (renderInfo.useVel)
            {
                prtUp = prtPtr->m_vel;

                if (prtUp.x == 0.0f && prtUp.y == 0.0f && prtUp.z == 0.0f)
                {
                    prtUp.z = 1.0f;
                }
            }
            else
            {
                prtUp.x = renderInfo.dirVec.x;
                prtUp.y = renderInfo.dirVec.y;
                prtUp.z = renderInfo.dirVec.z;
            }

            V3dNormalize(&prtUp, &prtUp);

            rw::V3d camToPrt;
            camToPrt = rw::sub(prtPos, camMat->pos);
            V3dNormalize(&camToPrt, &camToPrt);
            prtRight = rw::cross(prtUp, camToPrt);
            prtAt = rw::cross(prtUp, prtRight);

            prtMat.right = prtRight;
            prtMat.up = prtUp;
            prtMat.at = prtAt;
        }
        else if (renderInfo.isFlat)
        {
            prtMat = renderInfo.flatMat;
            prtAt = renderInfo.flatMat.at;
        }
        else
        {
            prtMat = *camMat;
            prtAt = camMat->at;
        }

        if (prtPtr->m_currRot > 0.0f)
        {
            RotateVecAboutVec(&prtRight, &prtMat.right, &prtAt, prtPtr->m_currRot * (3.14159f / 180.0f));
            prtUp = rw::cross(prtAt, prtRight);
        }
        else
        {
            prtRight = prtMat.right;
            prtUp = prtMat.up;
        }

        renderInfo.size.x = renderInfo.size.x + (((prtPtr->m_randR / FX_PRT_MULT_SCALE) - 0.5f) * renderInfo.sizeBias.x);
        renderInfo.size.y = renderInfo.size.y + (((prtPtr->m_randG / FX_PRT_MULT_SCALE) - 0.5f) * renderInfo.sizeBias.y);

        if (prtPtr->m_multSize < FX_PRT_MULT_ONE)
        {
            renderInfo.size.x = renderInfo.size.x * (prtPtr->m_multSize / FX_PRT_MULT_SCALE);
            renderInfo.size.y = renderInfo.size.y * (prtPtr->m_multSize / FX_PRT_MULT_SCALE);
        }

        renderInfo.colour.red = 0;
        renderInfo.colour.green = 0;
        renderInfo.colour.blue = 0;

        if (renderInfo.hasAnimTextures)
        {
            if (renderInfo.currTexId == 1)
            {
                pNewRaster = m_texturePtr->raster;
            }
            else if (renderInfo.currTexId == 2)
            {
                if (m_texturePtr2)
                    pNewRaster = m_texturePtr2->raster;
                else
                    pNewRaster = m_texturePtr->raster;
            }
            else if (renderInfo.currTexId == 3)
            {
                if (m_texturePtr3)
                    pNewRaster = m_texturePtr3->raster;
                else
                    pNewRaster = m_texturePtr->raster;
            }
            else if (renderInfo.currTexId == 4)
            {
                if (m_texturePtr4)
                    pNewRaster = m_texturePtr4->raster;
                else
                    pNewRaster = m_texturePtr->raster;
            }
            else
            {
                pNewRaster = m_texturePtr->raster;
            }
        }
        else
        {
            pNewRaster = m_texturePtr->raster;
        }

        if (pRaster != pNewRaster)
        {
            RenderEnd();
            pRaster = pNewRaster;
            RenderBegin(pRaster, NULL, rw::im3d::VERTEXUV);
        }

        rw::V3d left, right, top, bottom;
        top = rw::scale(prtUp, renderInfo.size.y * renderInfo.spriteRect.x);
        bottom = rw::scale(prtUp, renderInfo.size.y * renderInfo.spriteRect.y);
        left = rw::scale(prtRight, renderInfo.size.x * renderInfo.spriteRect.z);
        right = rw::scale(prtRight, renderInfo.size.x * renderInfo.spriteRect.w);

        RenderAddTri(prtPos.x + top.x + left.x, prtPos.y + top.y + left.y, prtPos.z + top.z + left.z, prtPos.x + bottom.x + right.x, prtPos.y + bottom.y + right.y,
                     prtPos.z + bottom.z + right.z, prtPos.x + top.x + right.x, prtPos.y + top.y + right.y, prtPos.z + top.z + right.z, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f,
                     renderInfo.colour.red, renderInfo.colour.green, renderInfo.colour.blue, renderInfo.colour.alpha, renderInfo.colour.red, renderInfo.colour.green,
                     renderInfo.colour.blue, renderInfo.colour.alpha, renderInfo.colour.red, renderInfo.colour.green, renderInfo.colour.blue, renderInfo.colour.alpha);

        RenderAddTri(prtPos.x + bottom.x + right.x, prtPos.y + bottom.y + right.y, prtPos.z + bottom.z + right.z, prtPos.x + top.x + left.x, prtPos.y + top.y + left.y,
                     prtPos.z + top.z + left.z, prtPos.x + bottom.x + left.x, prtPos.y + bottom.y + left.y, prtPos.z + bottom.z + left.z, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f,
                     renderInfo.colour.red, renderInfo.colour.green, renderInfo.colour.blue, renderInfo.colour.alpha, renderInfo.colour.red, renderInfo.colour.green,
                     renderInfo.colour.blue, renderInfo.colour.alpha, renderInfo.colour.red, renderInfo.colour.green, renderInfo.colour.blue, renderInfo.colour.alpha);
    }

    RenderEnd();
}

bool FxEmitterBP_c::UpdateParticle(float deltaTime, FxEmitterPrt_c* prtPtr)
{
    deltaTime = (prtPtr->m_fxSysPtr->m_timeMult_ui16 / FX_MULT_SCALE) * deltaTime;

    prtPtr->m_currLife += deltaTime;

    if (prtPtr->m_currLife >= prtPtr->m_life)
    {
        return true;
    }

    prtPtr->m_pos.x += prtPtr->m_vel.x * deltaTime;
    prtPtr->m_pos.y += prtPtr->m_vel.y * deltaTime;
    prtPtr->m_pos.z += prtPtr->m_vel.z * deltaTime;

    MovementInfo_t movementInfo;
    movementInfo.pos = prtPtr->m_pos;
    movementInfo.vel = prtPtr->m_vel;

    m_fxInfoMan.ProcessMovementInfo(prtPtr->m_fxSysPtr->m_currTime, prtPtr->m_currLife / prtPtr->m_life, deltaTime, prtPtr->m_fxSysPtr->m_bpPtr->m_length, false, &movementInfo);
    prtPtr->m_pos = movementInfo.pos;
    prtPtr->m_vel = movementInfo.vel;

    if (movementInfo.hasFloatInfo || movementInfo.hasUnderwaterInfo)
    {
        ZoneScopedN("fx water level");
        float waterLevel;
        bool waterFound = CWaterLevel::GetWaterLevel(prtPtr->m_pos.x, prtPtr->m_pos.y, prtPtr->m_pos.z, &waterLevel, true, NULL);

        if (movementInfo.hasFloatInfo && waterFound)
        {
            if (prtPtr->m_pos.z < waterLevel)
            {
                prtPtr->m_pos.z = waterLevel;
            }
        }

        if (movementInfo.hasUnderwaterInfo)
        {
            if (!waterFound || prtPtr->m_pos.z > waterLevel)
            {
                return true;
            }
        }
    }

    if ((movementInfo.rot[0] > 0.0f || movementInfo.rot[1] > 0.0f) && (movementInfo.rot[2] > 0.0f || movementInfo.rot[3] > 0.0f))
    {
        if (prtPtr->m_randR < 128)
        {
            float d = prtPtr->m_randR / 128.0f;
            float rotSpeed = movementInfo.rot[0] + d * (movementInfo.rot[1] - movementInfo.rot[0]);
            float rotFrame = deltaTime * rotSpeed * prtPtr->m_multRot / FX_PRT_MULT_SCALE;
            prtPtr->m_currRot += rotFrame;
        }
        else
        {
            float d = (prtPtr->m_randR - 128.0f) / 128.0f;
            float rotSpeed = movementInfo.rot[2] + d * (movementInfo.rot[3] - movementInfo.rot[2]);
            float rotFrame = deltaTime * rotSpeed * prtPtr->m_multRot / FX_PRT_MULT_SCALE;
            prtPtr->m_currRot -= rotFrame;
        }
    }
    else if (movementInfo.rot[0] > 0.0f || movementInfo.rot[1] > 0.0f)
    {
        float d = prtPtr->m_randR / FX_PRT_MULT_SCALE;
        float rotSpeed = movementInfo.rot[0] + d * (movementInfo.rot[1] - movementInfo.rot[0]);
        float rotFrame = deltaTime * rotSpeed * prtPtr->m_multRot / FX_PRT_MULT_SCALE;
        prtPtr->m_currRot += rotFrame;
    }
    else if (movementInfo.rot[2] > 0.0f || movementInfo.rot[3] > 0.0f)
    {
        float d = prtPtr->m_randR / FX_PRT_MULT_SCALE;
        float rotSpeed = movementInfo.rot[2] + d * (movementInfo.rot[3] - movementInfo.rot[2]);
        float rotFrame = deltaTime * rotSpeed * prtPtr->m_multRot / FX_PRT_MULT_SCALE;
        prtPtr->m_currRot -= rotFrame;
    }

    return false;
}

bool FxEmitterBP_c::IsFxInfoPresent(int32 type)
{
    for (int32 i = 0; i < m_fxInfoMan.m_numFxInfos; i++)
    {
        if (m_fxInfoMan.m_fxInfoPtrs[i]->m_type == type)
        {
            return true;
        }
    }

    return false;
}

// smoke, dust, fire, steam and splashes facing the camera, by their textures: not sparks, trails, glows or debris, nor
// what lies flat or along a direction
bool FxEmitterBP_c::CanBeSoft(FxName32_t* textureInfo, int32 version)
{
    if (IsFxInfoPresent(FX_INFO_TRAIL_DATA) || IsFxInfoPresent(FX_INFO_FLAT_DATA) || IsFxInfoPresent(FX_INFO_DIR_DATA) || IsFxInfoPresent(FX_INFO_HEATHAZE_DATA))
        return false;

    int32 numTextures = version > 101 ? FX_NUM_PRIM_TEXTURES : 1;
    for (int32 i = 0; i < numTextures; i++)
    {
        if (i > 0 && strcmp(textureInfo[i].txt, "NULL") == 0)
            continue;

        bool found = false;
        for (int32 j = 0; j < FX_NUM_SOFT_TEXTURES && !found; j++)
            found = rw::strncmp_ci(textureInfo[i].txt, FX_SOFT_TEXTURES[j], (int)strlen(FX_SOFT_TEXTURES[j])) == 0;
        if (!found)
            return false;
    }

    return true;
}

bool FxEmitterBP_c::FreePrtFromPrim(FxSystem_c* pFxSys)
{
    FxEmitterPrt_c* pPrt = (FxEmitterPrt_c*)m_particleList.GetHead();

    while (pPrt)
    {
        FxEmitterPrt_c* pPrtNext = (FxEmitterPrt_c*)m_particleList.GetNext(pPrt);

        if (pPrt->m_fxSysPtr == pFxSys)
        {
            m_particleList.RemoveItem(pPrt);

            g_fxMan.ReturnParticle(pPrt);

            return true;
        }

        pPrt = pPrtNext;
    }

    return false;
}

bool FxEmitter_c::Init(FxPrimBP_c* fxPrimBPPtr, FxSystem_c* fxSysPtr)
{
    m_bpPtr = fxPrimBPPtr;
    m_fxSysPtr = fxSysPtr;

    m_particleCount = 0.0f;

    return true;
}

void FxEmitter_c::Update(float currTime, float deltaTime)
{
    if (m_enabled)
    {
        if (!m_fxSysPtr->m_stopParticleCreation)
        {
            CreateParticles(currTime, deltaTime);
        }
    }
}

void FxEmitter_c::Reset()
{
    m_particleCount = 0.0f;
}

void FxEmitter_c::AddParticle(rw::V3d* pos, rw::V3d* vel, float timeSince, FxPrtMult_c* fxMults, float zRot, float brightness, bool createLocal)
{
    EmissionInfo_t emissionInfo;
    m_bpPtr->m_fxInfoMan.ProcessEmissionInfo(0.0f, 0.0f, m_fxSysPtr->m_bpPtr->m_length, m_fxSysPtr->m_useConstTime, &emissionInfo);

    rw::Matrix* pWldMat = g_fxMan.FxRwMatrixCreate();
    rw::Matrix* pCompositeMat = g_fxMan.FxRwMatrixCreate();
    rw::Matrix* pOffsetMat = g_fxMan.FxRwMatrixCreate();

    pOffsetMat->setIdentity();
    pOffsetMat->pos.x = pos->x;
    pOffsetMat->pos.y = pos->y;
    pOffsetMat->pos.z = pos->z;
    pOffsetMat->update();

    if (m_fxSysPtr->m_parentMat == NULL)
    {
        *pCompositeMat = *pOffsetMat;
    }
    else
    {
        rw::Matrix::mult(pCompositeMat, pOffsetMat, m_fxSysPtr->m_parentMat);
    }

    rw::Matrix* pRwMat = g_fxMan.FxRwMatrixCreate();
    m_bpPtr->GetRWMatrix(pRwMat);
    rw::Matrix::mult(pWldMat, pRwMat, pCompositeMat);
    g_fxMan.FxRwMatrixDestroy(pRwMat);

    FxEmitterPrt_c* prtPtr = CreateParticle(&emissionInfo, pWldMat, vel, timeSince, fxMults, brightness, createLocal);
    if (prtPtr && zRot >= 0.0f)
    {
        prtPtr->m_zRot = zRot * 0.5f;
    }

    g_fxMan.FxRwMatrixDestroy(pOffsetMat);
    g_fxMan.FxRwMatrixDestroy(pCompositeMat);
    g_fxMan.FxRwMatrixDestroy(pWldMat);
}

void FxEmitter_c::AddParticle(rw::Matrix* mat, rw::V3d* vel, float timeSince, FxPrtMult_c* fxMults, float zRot, float brightness, bool createLocal)
{
    EmissionInfo_t emissionInfo;
    m_bpPtr->m_fxInfoMan.ProcessEmissionInfo(0.0f, 0.0f, m_fxSysPtr->m_bpPtr->m_length, m_fxSysPtr->m_useConstTime, &emissionInfo);

    rw::Matrix* pWldMat = g_fxMan.FxRwMatrixCreate();
    rw::Matrix* pCompositeMat = g_fxMan.FxRwMatrixCreate();
    rw::Matrix* pOffsetMat = g_fxMan.FxRwMatrixCreate();

    pOffsetMat->setIdentity();
    *pOffsetMat = *mat;
    pOffsetMat->update();

    if (m_fxSysPtr->m_parentMat == NULL)
    {
        *pCompositeMat = *pOffsetMat;
    }
    else
    {
        rw::Matrix::mult(pCompositeMat, pOffsetMat, m_fxSysPtr->m_parentMat);
    }

    rw::Matrix* pRwMat = g_fxMan.FxRwMatrixCreate();
    m_bpPtr->GetRWMatrix(pRwMat);
    rw::Matrix::mult(pWldMat, pRwMat, pCompositeMat);
    g_fxMan.FxRwMatrixDestroy(pRwMat);

    FxEmitterPrt_c* prtPtr = CreateParticle(&emissionInfo, pWldMat, vel, timeSince, fxMults, brightness, createLocal);
    if (prtPtr && zRot >= 0.0f)
    {
        prtPtr->m_zRot = zRot * 0.5f;
    }

    g_fxMan.FxRwMatrixDestroy(pOffsetMat);
    g_fxMan.FxRwMatrixDestroy(pCompositeMat);
    g_fxMan.FxRwMatrixDestroy(pWldMat);
}

void FxEmitter_c::CreateParticles(float currTime, float deltaTime)
{
    ZoneScopedN("FxEmitter_c::CreateParticles");

    // optimisation: with the pool empty nothing would be made, only the systems that must create free one up
    if (g_fxMan.m_emitterParticleList.GetNumItems() == 0 && !m_fxSysPtr->m_mustCreatePrts)
    {
        m_particleCount -= (int32)m_particleCount;
        return;
    }

    EmissionInfo_t emissionInfo;
    m_bpPtr->m_fxInfoMan.ProcessEmissionInfo(currTime, deltaTime, m_fxSysPtr->m_bpPtr->m_length, m_fxSysPtr->m_useConstTime, &emissionInfo);

    float rateMult = m_fxSysPtr->m_rateMult_ui16 / FX_MULT_SCALE;

    float fadeRatio;
    float lodStart = FX_DIV64(((FxEmitterBP_c*)m_bpPtr)->m_lodStart_ui16);
    float lodEnd = FX_DIV64(((FxEmitterBP_c*)m_bpPtr)->m_lodEnd_ui16);

    if (m_fxSysPtr->m_distToCam < lodStart)
    {
        fadeRatio = 1.0f;
    }
    else if (m_fxSysPtr->m_distToCam > lodEnd)
    {
        fadeRatio = 0.0f;
    }
    else
    {
        fadeRatio = 1.0f - (m_fxSysPtr->m_distToCam - lodStart) / (lodEnd - lodStart);
    }

    m_particleCount += rateMult * (fadeRatio * emissionInfo.count);

    // dropping the whole particles the weather holds back, they used to pile up and burst out when it changed
    if (CWeather::Wind < emissionInfo.weather[0] || CWeather::Wind > emissionInfo.weather[1])
    {
        m_particleCount -= (int32)m_particleCount;
        return;
    }

    if (CWeather::Rain < emissionInfo.weather[2] || CWeather::Rain > emissionInfo.weather[3])
    {
        m_particleCount -= (int32)m_particleCount;
        return;
    }

    if (m_particleCount < 1.0f)
    {
        return;
    }

    rw::Matrix* pWldMat = g_fxMan.FxRwMatrixCreate();
    rw::Matrix* pCompositeMat = g_fxMan.FxRwMatrixCreate();

    m_fxSysPtr->m_offsetMat.update();

    if (m_fxSysPtr->m_parentMat == NULL)
    {
        *pCompositeMat = m_fxSysPtr->m_offsetMat;
    }
    else
    {
        rw::Matrix::mult(pCompositeMat, &m_fxSysPtr->m_offsetMat, m_fxSysPtr->m_parentMat);
    }

    rw::Matrix* pRwMat = g_fxMan.FxRwMatrixCreate();
    m_bpPtr->GetRWMatrix(pRwMat);
    rw::Matrix::mult(pWldMat, pRwMat, pCompositeMat);
    g_fxMan.FxRwMatrixDestroy(pRwMat);

    for (int32 i = 0; i < (int32)m_particleCount; i++)
    {
        FxPrtMult_c fxMult;
        CreateParticle(&emissionInfo, pWldMat, NULL, (i / m_particleCount) * deltaTime, &fxMult, 1.2f, m_fxSysPtr->m_createLocal);
    }

    m_particleCount -= (int32)m_particleCount;

    g_fxMan.FxRwMatrixDestroy(pCompositeMat);
    g_fxMan.FxRwMatrixDestroy(pWldMat);
}

FxEmitterPrt_c* FxEmitter_c::CreateParticle(EmissionInfo_t* emissionInfo, rw::Matrix* wldMat, rw::V3d* velOverride, float timeSince, FxPrtMult_c* fxMults, float brightness,
                                            bool createLocal)
{
    FxEmitterPrt_c* prtPtr = (FxEmitterPrt_c*)g_fxMan.GetParticle(FX_PRIM_EMITTER);

    if (prtPtr == NULL && m_fxSysPtr->m_mustCreatePrts)
    {
        g_fxMan.FreeUpParticle();
        prtPtr = (FxEmitterPrt_c*)g_fxMan.GetParticle(FX_PRIM_EMITTER);
    }

    if (prtPtr)
    {
        prtPtr->m_life = fxMults->m_life * (emissionInfo->life.x + FX_RAND_SIGNED() * emissionInfo->life.y);
        prtPtr->m_currLife = 0.0f;
        prtPtr->m_fxSysPtr = m_fxSysPtr;
        prtPtr->m_multR = fxMults->m_red * FX_PRT_MULT_SCALE;
        prtPtr->m_multG = fxMults->m_green * FX_PRT_MULT_SCALE;
        prtPtr->m_multB = fxMults->m_blue * FX_PRT_MULT_SCALE;
        prtPtr->m_multA = fxMults->m_alpha * FX_PRT_MULT_SCALE;
        prtPtr->m_multSize = fxMults->m_size * FX_PRT_MULT_SCALE;
        prtPtr->m_multRot = fxMults->m_rot * FX_PRT_MULT_SCALE;
        prtPtr->m_localToSystem = createLocal;
        prtPtr->m_randR = (0.0f + (rand() % 10000) * 0.0001f) * FX_PRT_MULT_SCALE;
        prtPtr->m_randG = (0.0f + (rand() % 10000) * 0.0001f) * FX_PRT_MULT_SCALE;
        prtPtr->m_randB = (0.0f + (rand() % 10000) * 0.0001f) * FX_PRT_MULT_SCALE;
        prtPtr->m_brightness = brightness * FX_PRT_BRIGHTNESS_SCALE;
        prtPtr->m_currRot = emissionInfo->rot[0] + (0.0f + (rand() % 10000) * 0.0001f) * (emissionInfo->rot[1] - emissionInfo->rot[0]);
        prtPtr->m_zRot = FX_PRT_NO_ZROT;

        if (prtPtr->m_localToSystem)
        {
            m_bpPtr->GetRWMatrix(wldMat);
        }

        float randX, randY, randZ;

        if (fabs(emissionInfo->radius) >= (double)0.001f)
        {
            float scale;

            randX = FX_RAND_SIGNED();
            randY = FX_RAND_SIGNED();
            randZ = FX_RAND_SIGNED();
            if (emissionInfo->radius < 0.0f)
            {
                scale = 1.0 / sqrt(randX * randX + randY * randY + randZ * randZ);
            }
            else
            {
                scale = 1.0 / sqrt(randX * randX + randY * randY + randZ * randZ);
                scale = (0.0f + (rand() % 10000) * 0.0001f) * scale;
            }

            randX *= scale * emissionInfo->radius;
            randY *= scale * emissionInfo->radius;
            randZ *= scale * emissionInfo->radius;
        }
        else
        {
            randX = emissionInfo->sizeMin.x + (0.0f + (rand() % 10000) * 0.0001f) * (emissionInfo->sizeMax.x - emissionInfo->sizeMin.x);
            randY = emissionInfo->sizeMin.y + (0.0f + (rand() % 10000) * 0.0001f) * (emissionInfo->sizeMax.y - emissionInfo->sizeMin.y);
            randZ = emissionInfo->sizeMin.z + (0.0f + (rand() % 10000) * 0.0001f) * (emissionInfo->sizeMax.z - emissionInfo->sizeMin.z);
        }

        randX += emissionInfo->pos.x;
        randY += emissionInfo->pos.y;
        randZ += emissionInfo->pos.z;

        prtPtr->m_pos.x = wldMat->pos.x + randX * wldMat->right.x + randY * wldMat->up.x + randZ * wldMat->at.x;
        prtPtr->m_pos.y = wldMat->pos.y + randX * wldMat->right.y + randY * wldMat->up.y + randZ * wldMat->at.y;
        prtPtr->m_pos.z = wldMat->pos.z + randX * wldMat->right.z + randY * wldMat->up.z + randZ * wldMat->at.z;

        if (velOverride)
        {
            prtPtr->m_vel = *velOverride;
        }
        else
        {
            float theta = (0.0f + (rand() % 10000) * 0.0001f) * 6.28318f;
            float phi = (0.0f + (rand() % 10000) * 0.0001f) * (emissionInfo->angle.y * (3.14159f / 180.0f) - emissionInfo->angle.x * (3.14159f / 180.0f)) +
                        emissionInfo->angle.x * (3.14159f / 180.0f);

            rw::V3d vecLcl;
            rw::V3d vecWld;

            float fSinPhi = CMaths::SinTabel(phi);

            vecLcl.x = fSinPhi * CMaths::CosTabel(theta);
            vecLcl.y = CMaths::CosTabel(phi);
            vecLcl.z = fSinPhi * CMaths::SinTabel(theta);

            rw::V3d wldEmissionDir;
            rw::V3d lclEmissionDir;

            if (emissionInfo->dir.x > 10.0f)
            {
                lclEmissionDir.x = prtPtr->m_pos.x;
                lclEmissionDir.y = prtPtr->m_pos.y;
                lclEmissionDir.z = prtPtr->m_pos.z;
            }
            else
            {
                lclEmissionDir.x = emissionInfo->dir.x;
                lclEmissionDir.y = emissionInfo->dir.y;
                lclEmissionDir.z = emissionInfo->dir.z;

                V3dNormalize(&lclEmissionDir, &lclEmissionDir);
            }

            rw::V3d::transformVectors(&wldEmissionDir, &lclEmissionDir, 1, wldMat);

            RotateVecIntoVec(&vecWld, &vecLcl, &wldEmissionDir);

            float speed = emissionInfo->speed.x + FX_RAND_SIGNED() * emissionInfo->speed.y;
            prtPtr->m_vel.x = vecWld.x * speed;
            prtPtr->m_vel.y = vecWld.y * speed;
            prtPtr->m_vel.z = vecWld.z * speed;
        }

        prtPtr->m_vel.x += m_fxSysPtr->m_velAdd.x;
        prtPtr->m_vel.y += m_fxSysPtr->m_velAdd.y;
        prtPtr->m_vel.z += m_fxSysPtr->m_velAdd.z;

        // dead already (no life or out of the water), back to the pool instead of a frame drawn past its end
        if (((FxEmitterBP_c*)m_bpPtr)->UpdateParticle(timeSince, prtPtr))
        {
            g_fxMan.ReturnParticle(prtPtr);
            return NULL;
        }

        m_bpPtr->m_particleList.AddItem(prtPtr);
    }

    return prtPtr;
}
