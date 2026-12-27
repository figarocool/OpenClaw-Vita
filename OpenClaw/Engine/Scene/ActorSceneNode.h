#ifndef __ACTORSCENENODE_H__
#define __ACTORSCENENODE_H__

#include "../SharedDefines.h"
#include "../Scene/SceneNodes.h"

// Disegna un attore
class SDL2ActorSceneNode : public SceneNode
{
public:
    SDL2ActorSceneNode(const uint32 actorId,
        BaseRenderComponent* pRenderComponent,
        RenderPass renderPass,
        Point position,
        int32 zCoord);

    virtual ~SDL2ActorSceneNode();

    // Funzioni riscritte
    virtual void VRender(Scene* pScene);

protected:
};

#endif