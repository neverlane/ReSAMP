#pragma once

struct GlobalSceneTag
{
    rw::World* world;
    rw::Camera* camera;
};

typedef struct GlobalSceneTag GlobalScene;

// defined in App/Skeleton.cpp
extern GlobalScene Scene;
