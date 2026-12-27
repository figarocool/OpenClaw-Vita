#ifndef __TILEPLANESCENENODE_H__
#define __TILEPLANESCENENODE_H__

#include "../SharedDefines.h"
#include "../Scene/SceneNodes.h"

// Disegna un piano fatto di quadretti
class SDL2TilePlaneSceneNode : public SceneNode
{
public:
    SDL2TilePlaneSceneNode(const uint32 actorId,
        BaseRenderComponent* pRenderComponent,
        RenderPass renderPass,
        Point position);

    virtual ~SDL2TilePlaneSceneNode();

    // Funzioni riscritte
    virtual void VRender(Scene* pScene);
    // Lo sfondo scorre piu' piano del livello: anche oltre la sua larghezza va sempre disegnato
    virtual bool VIsVisible(Scene* pScene) const override { return true; }

protected:
};

#endif