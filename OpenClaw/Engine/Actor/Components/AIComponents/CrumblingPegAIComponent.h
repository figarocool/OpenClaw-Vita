#ifndef __CRUMBLINGPEGAICOMPONENT_H__
#define __CRUMBLINGPEGAICOMPONENT_H__

#include "../../../SharedDefines.h"
#include "../../ActorComponent.h"
#include "../AnimationComponent.h"

#include <Box2D/Box2D.h>

class AnimationComponent;
// Piattaforma che si sbriciola dopo che Claw ci e' salito
class CrumblingPegAIComponent : public ActorComponent, public AnimationObserver
{
public:
    CrumblingPegAIComponent();
    virtual ~CrumblingPegAIComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }
    virtual void VPostInit() override;
    virtual void VUpdate(uint32 msDiff) override;

    virtual bool VInit(TiXmlElement* data) override;
    virtual TiXmlElement* VGenerateXml() override;

    void OnContact(b2Body* pBody);

    // Da AnimationObserver
    virtual void VOnAnimationFrameChanged(Animation* pAnimation, AnimationFrame* pLastFrame, AnimationFrame* pNewFrame) override;
    virtual void VOnAnimationLooped(Animation* pAnimation) override;

    void ClawDiedDelegate(IEventDataPtr pEventData);

private:
    shared_ptr<IGamePhysics> m_pPhysics;

    CrumblingPegDef m_Properties;
    bool m_bCrumbling;

    // Solo per le assi in fila
    bool IsInRow() const { return m_Properties.rowId >= 0; }
    bool IsClawStandingInside() const;
    void SetTileHidden(bool bHidden);
    void StartWaiting();
    void Crumble();

    bool m_bWaiting;
    int m_GivingWay = 0;
    int m_WaitTime;
    static std::vector<CrumblingPegAIComponent*> s_RowPlanks;
};

#endif
