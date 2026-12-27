#ifndef __PROJECTILE_AI_COMPONENT_H__
#define __PROJECTILE_AI_COMPONENT_H__

#include "../../../SharedDefines.h"
#include "../../ActorComponent.h"
#include "../Animation.h"
#include "../AnimationComponent.h"


// Un colpo in volo: proiettile, magia, dinamite, coltello
class ProjectileAIComponent : public ActorComponent, public AnimationObserver
{
public:
    ProjectileAIComponent();
    virtual ~ProjectileAIComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }
    virtual void VPostInit() override;

    virtual void VUpdate(uint32 msDiff) override;

    virtual bool VInit(TiXmlElement* data) override;
    virtual TiXmlElement* VGenerateXml() override;

    void OnCollidedWithSolidTile();
    void OnCollidedWithActor(Actor* pActorWhoWasShot);

    virtual void VOnAnimationLooped(Animation* pAnimation) override;

    // Distrugge i colpi tirati da questo attore che entrano nell'area
    static void DestroyInArea(const SDL_Rect& area, uint32 sourceActorId);

private:
    static std::vector<ProjectileAIComponent*> s_Projectiles;

    void Detonate();

    // Dati letti dall'XML
    int32 m_Damage;
    // Danno dello scoppio, oltre a quello del colpo diretto
    int32 m_ExplosionDamage;
    DamageType m_DamageType;
    Point m_ProjectileSpeed;
    int m_SourceActorId;
    int m_DetonationTime;
    // Luccichii lasciati dietro in 300 millesimi, quanto dura ognuno
    int m_NumSparkles;
    // Alone di luce attorno al colpo
    std::string m_GlowImage;
    // Fotogrammi fermo prima di partire
    int m_StartDelay;

    // Dinamite: rimbalza due volte e poi si ferma
    void UpdateBounces();
    Point m_LastVelocity;
    int m_BounceCount;
    bool m_bDestroyAfterAnimLoop {false};
    std::string m_ImpactPrototype;
    std::string m_ImpactSound;

    // Stato interno
    shared_ptr<IGamePhysics> m_pPhysics;
    bool m_IsActive;
    std::vector<StrongActorPtr> m_PowerupSparkles;
    StrongActorPtr m_pGlow;
    float m_GravityScale;

    void AddSparkle();
    void UpdateTrail(uint32 msDiff);
    int m_TrailTime;
    bool m_bHasDetonationTime;
};

#endif
