#include "Lights.h"

#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Vector.h"
#include "RenderEnv.h"

#include <tracy/Tracy.hpp>

// a thread's world of lights
struct SLightSet
{
    rw::World* pWorld;
    rw::Light* pAmbient;
    rw::Light* pDirect;
    rw::Light* pExtraDirectionals[6];
};
static SLightSet s_mainSet, s_partSets[NUM_SCENE_PART_JOBS];

thread_local int32 NumExtraDirLightsInWorld;
thread_local rw::Light* pExtraDirectionals[6];
thread_local rw::Light* pDirect;
thread_local rw::Light* pAmbient;
rw::RGBAf AmbientLightColourForFrame;
rw::RGBAf AmbientLightColourForFrame_PedsCarsAndObjects;
rw::RGBAf DirectionalLightColourForFrame;

static thread_local rw::RGBAf AmbientLightColour;
static thread_local rw::RGBAf DirectionalLightColour;

void SetLightsWithTimeOfDayColour(rw::World* world)
{
    ZoneScopedN("SetLightsWithTimeOfDayColour");
    rw::Matrix Matrix;
    CVector OtherVec1, OtherVec2;

    if (pAmbient)
    {
        AmbientLightColourForFrame = g_renderEnv.ambient;
        AmbientLightColourForFrame_PedsCarsAndObjects = g_renderEnv.ambientObjects;
        pAmbient->setColor(AmbientLightColourForFrame.red, AmbientLightColourForFrame.green, AmbientLightColourForFrame.blue);
    }

    if (pDirect)
    {
        DirectionalLightColourForFrame = g_renderEnv.directional;
        pDirect->setColor(DirectionalLightColourForFrame.red, DirectionalLightColourForFrame.green, DirectionalLightColourForFrame.blue);

        CVector vecToSun = g_renderEnv.vecToSun;

        OtherVec1 = CVector(0.0f, 0.0f, 1.0f);
        OtherVec2 = CrossProduct(OtherVec1, vecToSun);
        OtherVec2.Normalise();
        OtherVec1 = CrossProduct(OtherVec2, vecToSun);

        Matrix.at.x = -vecToSun.x;
        Matrix.at.y = -vecToSun.y;
        Matrix.at.z = -vecToSun.z;
        Matrix.right.x = OtherVec1.x;
        Matrix.right.y = OtherVec1.y;
        Matrix.right.z = OtherVec1.z;
        Matrix.up.x = OtherVec2.x;
        Matrix.up.y = OtherVec2.y;
        Matrix.up.z = OtherVec2.z;
        pDirect->getFrame()->transform(&Matrix, rw::COMBINEREPLACE);
    }
}

static void UseLightSet(const SLightSet& set)
{
    pAmbient = set.pAmbient;
    pDirect = set.pDirect;
    memcpy(pExtraDirectionals, set.pExtraDirectionals, sizeof(set.pExtraDirectionals));
}

rw::World* LightsGetPartWorld(int32 job)
{
    return s_partSets[job].pWorld;
}

void LightsBeginPart(int32 job)
{
    const SLightSet& set = s_partSets[job];
    UseLightSet(set);
    set.pDirect->getFrame()->transform(&s_mainSet.pDirect->getFrame()->matrix, rw::COMBINEREPLACE);
    RemoveExtraDirectionalLights(set.pWorld);
    SetAmbientColours();
    DeActivateDirectional();
}

void LightsEndPart()
{
    UseLightSet(s_mainSet);
}

static rw::World* CreateLightSet(rw::World* world)
{
    rw::Frame* frame;
    int16 ExtraDirNum;

    if (world)
    {
        rw::RGBAf color;
        rw::V3d axis;

        pAmbient = rw::Light::create(rw::Light::AMBIENT);
        pAmbient->setFlags(rw::Light::LIGHTATOMICS);
        color.red = 0.25f;
        color.green = 0.25f;
        color.blue = 0.2f;
        pAmbient->setColor(color.red, color.green, color.blue);

        pDirect = rw::Light::create(rw::Light::DIRECTIONAL);
        pDirect->setFlags(rw::Light::LIGHTATOMICS);
        color.red = 1.0f;
        color.green = 0.85f;
        color.blue = 0.45f;
        pDirect->setColor(color.red, color.green, color.blue);
        pDirect->radius = 2.0f;
        frame = rw::Frame::create();
        pDirect->setFrame(frame);
        axis.x = 1.0f;
        axis.y = 1.0f;
        axis.z = 0.0f;
        frame->rotate(&axis, 160.0f, rw::COMBINEPRECONCAT);

        world->addLight(pAmbient);
        world->addLight(pDirect);

        for (ExtraDirNum = 0; ExtraDirNum < 6; ExtraDirNum++)
        {
            pExtraDirectionals[ExtraDirNum] = rw::Light::create(rw::Light::DIRECTIONAL);
            pExtraDirectionals[ExtraDirNum]->setFlags(0);
            color.red = 1.0f;
            color.green = 0.5f;
            color.blue = 0.0f;
            pExtraDirectionals[ExtraDirNum]->setColor(color.red, color.green, color.blue);
            pExtraDirectionals[ExtraDirNum]->radius = 2.0f;
            frame = rw::Frame::create();
            pExtraDirectionals[ExtraDirNum]->setFrame(frame);
            world->addLight(pExtraDirectionals[ExtraDirNum]);
        }
        return world;
    }

    return NULL;
}

rw::World* LightsCreate(rw::World* world)
{
    rw::BBox bbox;
    bbox.sup = {1.0f, 1.0f, 1.0f};
    bbox.inf = {-1.0f, -1.0f, -1.0f};
    // the main one last, it's the one in use then
    for (int32 i = 0; i <= NUM_SCENE_PART_JOBS; i++)
    {
        SLightSet* pSet = i < NUM_SCENE_PART_JOBS ? &s_partSets[i] : &s_mainSet;
        pSet->pWorld = pSet == &s_mainSet ? world : rw::World::create(&bbox);
        if (!CreateLightSet(pSet->pWorld))
            return NULL;
        pSet->pAmbient = pAmbient;
        pSet->pDirect = pDirect;
        memcpy(pSet->pExtraDirectionals, pExtraDirectionals, sizeof(pExtraDirectionals));
    }
    return world;
}

static rw::World* DestroyLightSet(rw::World* world)
{
    int16 ExtraDirNum;

    if (world)
    {
        if (pAmbient)
        {
            world->removeLight(pAmbient);
            pAmbient->destroy();
            pAmbient = NULL;
        }

        if (pDirect)
        {
            world->removeLight(pDirect);
            pDirect->getFrame()->destroy();
            pDirect->destroy();
            pDirect = NULL;
        }

        for (ExtraDirNum = 0; ExtraDirNum < 6; ExtraDirNum++)
        {
            if (pExtraDirectionals[ExtraDirNum])
            {
                world->removeLight(pExtraDirectionals[ExtraDirNum]);
                pExtraDirectionals[ExtraDirNum]->getFrame()->destroy();
                pExtraDirectionals[ExtraDirNum]->destroy();
                pExtraDirectionals[ExtraDirNum] = NULL;
            }
        }
    }

    return world;
}

rw::World* LightsDestroy(rw::World* world)
{
    for (SLightSet& set : s_partSets)
    {
        if (!set.pWorld)
            continue;
        UseLightSet(set);
        DestroyLightSet(set.pWorld);
        set.pWorld->destroy();
        set = {};
        UseLightSet(s_mainSet);
    }
    s_mainSet = {};
    return DestroyLightSet(world);
}

void WorldReplaceNormalLightsWithScorched(rw::World* world, float Darkness)
{
    rw::RGBAf color;

    color.red = Darkness;
    color.green = Darkness;
    color.blue = Darkness;
    pAmbient->setColor(color.red, color.green, color.blue);
    pDirect->setFlags(0);
}

static thread_local float LightStrengths[6];

void AddAnExtraDirectionalLight(rw::World* world, float DirX, float DirY, float DirZ, float R, float G, float B)
{
    rw::RGBAf color;
    CVector OtherVec1, OtherVec2;
    rw::Frame* pFrame;
    rw::Matrix* pMatrix;
    float OurStrength, LowestStrength;
    int32 SlotToBeAdded;
    int32 C;
    int32 NumExtraDirectionalsWeCanHave;

    OurStrength = CMaths::Max(CMaths::Max(R, G), B);

    SlotToBeAdded = -1;

    NumExtraDirectionalsWeCanHave = 4;
    if (g_renderEnv.bInterior)
        NumExtraDirectionalsWeCanHave = 6;

    if (NumExtraDirLightsInWorld < NumExtraDirectionalsWeCanHave)
    {
        SlotToBeAdded = NumExtraDirLightsInWorld;
    }
    else
    {
        LowestStrength = OurStrength;

        for (C = 0; C < NumExtraDirectionalsWeCanHave; C++)
        {
            if (LightStrengths[C] < LowestStrength)
            {
                LowestStrength = LightStrengths[C];
                SlotToBeAdded = C;
            }
        }
    }

    if (SlotToBeAdded >= 0)
    {
        color.red = R;
        color.green = G;
        color.blue = B;
        pExtraDirectionals[SlotToBeAdded]->setColor(color.red, color.green, color.blue);

        pFrame = pExtraDirectionals[SlotToBeAdded]->getFrame();
        pMatrix = (&pFrame->matrix);

        pMatrix->at.x = -DirX;
        pMatrix->at.y = -DirY;
        pMatrix->at.z = -DirZ;

        pMatrix->update();
        pFrame->updateObjects();

        pExtraDirectionals[SlotToBeAdded]->setFlags(rw::Light::LIGHTATOMICS);

        LightStrengths[SlotToBeAdded] = OurStrength;

        NumExtraDirLightsInWorld = MIN(NumExtraDirLightsInWorld + 1, NumExtraDirectionalsWeCanHave);
    }
}

void RemoveExtraDirectionalLights(rw::World* world)
{
    int32 C;

    for (C = 0; C < 6; C++)
        pExtraDirectionals[C]->setFlags(0);

    NumExtraDirLightsInWorld = 0;
}

void SetBrightMarkerColours(float Mult)
{
    AmbientLightColour.red = 0.6f;
    AmbientLightColour.green = 0.6f;
    AmbientLightColour.blue = 0.6f;

    DirectionalLightColour.red = 1.0f;
    DirectionalLightColour.green = 1.0f;
    DirectionalLightColour.blue = 1.0f;

    pAmbient->setColor(AmbientLightColour.red, AmbientLightColour.green, AmbientLightColour.blue);
    pDirect->setColor(DirectionalLightColour.red, DirectionalLightColour.green, DirectionalLightColour.blue);
}

void ReSetAmbientAndDirectionalColours()
{
    pAmbient->setColor(AmbientLightColourForFrame.red, AmbientLightColourForFrame.green, AmbientLightColourForFrame.blue);
    pDirect->setColor(DirectionalLightColourForFrame.red, DirectionalLightColourForFrame.green, DirectionalLightColourForFrame.blue);
}

void DeActivateDirectional()
{
    pDirect->setFlags(0);
}

void ActivateDirectional()
{
    pDirect->setFlags(rw::Light::LIGHTATOMICS);
}

void SetAmbientColours()
{
    pAmbient->setColor(AmbientLightColourForFrame.red, AmbientLightColourForFrame.green, AmbientLightColourForFrame.blue);
}

void SetAmbientColours(rw::RGBAf* pRgba)
{
    pAmbient->setColor(pRgba->red, pRgba->green, pRgba->blue);
}

void SetDirectionalColours(rw::RGBAf* pRgba)
{
    pDirect->setColor(pRgba->red, pRgba->green, pRgba->blue);
}

void SetLightColoursForPedsCarsAndObjects(float Mult)
{
    AmbientLightColour.red = CMaths::MultNorm(AmbientLightColourForFrame_PedsCarsAndObjects.red, Mult);
    AmbientLightColour.green = CMaths::MultNorm(AmbientLightColourForFrame_PedsCarsAndObjects.green, Mult);
    AmbientLightColour.blue = CMaths::MultNorm(AmbientLightColourForFrame_PedsCarsAndObjects.blue, Mult);

    DirectionalLightColour.red = CMaths::MultNorm(DirectionalLightColourForFrame.red, Mult);
    DirectionalLightColour.green = CMaths::MultNorm(DirectionalLightColourForFrame.green, Mult);
    DirectionalLightColour.blue = CMaths::MultNorm(DirectionalLightColourForFrame.blue, Mult);

    AmbientLightColour.red = g_renderEnv.ambientAdded.red + AmbientLightColour.red;
    AmbientLightColour.green = g_renderEnv.ambientAdded.green + AmbientLightColour.green;
    AmbientLightColour.blue = g_renderEnv.ambientAdded.blue + AmbientLightColour.blue;

    pAmbient->setColor(AmbientLightColour.red, AmbientLightColour.green, AmbientLightColour.blue);
    pDirect->setColor(DirectionalLightColour.red, DirectionalLightColour.green, DirectionalLightColour.blue);
}

static thread_local rw::RGBAf originalAmbientColour;
static thread_local rw::RGBAf originalDirectionalColour;

void StoreAndSetLightsForInfraredVisionHeatObjects(const rw::RGBAf& colour)
{
    originalAmbientColour = AmbientLightColour;
    originalDirectionalColour = DirectionalLightColour;

    pAmbient->setColor(colour.red, colour.green, colour.blue);
    pDirect->setColor(colour.red, colour.green, colour.blue);
}

void RestoreLightsForInfraredVisionHeatObjects()
{
    pAmbient->setColor(originalAmbientColour.red, originalAmbientColour.green, originalAmbientColour.blue);
    pDirect->setColor(originalDirectionalColour.red, originalDirectionalColour.green, originalDirectionalColour.blue);
}

void SetLightsForInfraredVisionDefaultObjects()
{
    rw::RGBAf InfraredVisionFXColorDefault = {0.0f, 0.0f, 1.0f, 1.0f};

    pAmbient->setColor(InfraredVisionFXColorDefault.red, InfraredVisionFXColorDefault.green, InfraredVisionFXColorDefault.blue);
    pDirect->setColor(InfraredVisionFXColorDefault.red, InfraredVisionFXColorDefault.green, InfraredVisionFXColorDefault.blue);
}

void SetLightsForNightVision()
{
    rw::RGBAf NightVisionFXColor = {0.0f, 1.0f, 0.0f, 1.0f};

    pAmbient->setColor(NightVisionFXColor.red, NightVisionFXColor.green, NightVisionFXColor.blue);
    pDirect->setColor(NightVisionFXColor.red, NightVisionFXColor.green, NightVisionFXColor.blue);
}
