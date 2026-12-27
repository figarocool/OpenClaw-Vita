#ifndef __FOLLOWABLE_COMPONENT__
#define __FOLLOWABLE_COMPONENT__

#include "../ActorComponent.h"

//=====================================================================================================================
// FollowableComponent
//=====================================================================================================================

typedef std::map<std::string, Actor*> FollowingActorsMap;

class PositionComponent;
class ActorRenderComponent;
// Immagine che segue un attore, come il fumetto di chi parla
class FollowableComponent : public ActorComponent
{
public:
    FollowableComponent();
    virtual ~FollowableComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* data) override;
    virtual void VPostInit() override;
    virtual TiXmlElement* VGenerateXml() override;

    virtual void VUpdate(uint32 msDiff) override;

    bool IsActive() { return m_MsDuration > 0; }
    // Nel gioco parla un solo nemico alla volta. Claw ha la sua voce a parte
    static bool IsEnemySpeaking() { return s_pSpeakingEnemy != NULL; }
    void SetSpeakingEnemy() { s_pSpeakingEnemy = this; }
    void Activate(int msDuration);
    void Deactivate();

private:
    // Dati letti dall'XML
    Point m_Offset;
    std::string m_ImageSet;
    std::string m_AnimationPath;

    // Dati interni
    PositionComponent* m_pPositionComponent;

    PositionComponent* m_pTargetPositionComponent;
    ActorRenderComponent* m_pTargetRenderComponent;
    Actor* m_pFollowingActor;

    int m_MsDuration;
    int m_CurrentMsDuration;

    static FollowableComponent* s_pSpeakingEnemy;
};

#endif