#pragma once

#include "../EnemyAIStateComponent.h"
#include "../../AnimationComponent.h"

// Omar, ultimo boss (livello 14).
// Prima parte: gli gira attorno uno scudo di fuoco o di ghiaccio. Lo ferisce solo la spada
// dell'elemento opposto, gli altri colpi lo curano. Dopo ogni ferita cambia posto e scudo.
// Seconda parte: in cima, senza scudo, lancia sfere di energia e si sposta a ogni colpo.
class OmarAIStateComponent : public BaseBossAIStateComponennt, public AnimationObserver
{
public:
    OmarAIStateComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VDelegateInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;

    // Funzioni di EnemyAIStateComponent
    virtual void VOnStateEnter(BaseEnemyAIStateComponent* pPreviousState) override;
    virtual void VOnStateLeave(BaseEnemyAIStateComponent* pNextState) override;
    virtual EnemyAIState VGetStateType() const override { return EnemyAIState_BrainOmar; }
    virtual void VUpdate(uint32 msDiff) override;
    virtual bool VCanEnter() override { return true; }

    // Funzioni di AnimationObserver
    virtual void VOnAnimationFrameChanged(Animation* pAnimation, AnimationFrame* pLastFrame, AnimationFrame* pNewFrame) override;
    virtual void VOnAnimationLooped(Animation* pAnimation) override;

    // Funzioni di HealthObserver
    virtual void VOnHealthChanged(int32 oldHealth, int32 newHealth, DamageType damageType, Point impactPoint, int sourceActorId) override;
    virtual bool VCanResistDamage(DamageType damageType, Point impactPoint) override;
    virtual void VOnResistDamage(DamageType damageType, Point impactPoint) override;

protected:
    virtual void VOnBossFightStarted() override;
    virtual void VOnBossFightEnded(bool isBossDead) override;

private:
    static const int SHIELD_COUNT = 9;

    void Reset();
    void CreateShield();
    void RemoveShield();
    void UpdateShield(uint32 msDiff);
    void UpdateSwords(uint32 msDiff);
    void StartTeleport(const Point& destination);
    void FinishTeleport();
    // Un numero da 0 a 999 ogni 33 millesimi, altrimenti -1
    int RollDice(uint32 msDiff);
    void Speak();

    bool m_bSecondPart;
    bool m_bIceShield;
    bool m_bCastingMagic;
    bool m_bShotDone;
    bool m_bLeftSpot;
    int m_TeleportLeft;     // Maggiore di zero: si sta spostando e non si puo' colpire
    int m_DiceTimer;        // I dadi si tirano ogni 33 millesimi
    int m_Invulnerable;
    uint32 m_VoiceEnd;
    int m_SwordTimer;
    double m_ShieldAngle;
    int m_ShieldSoundLeft;  // Quanto manca alla fine del ronzio
    Point m_Destination;
    std::vector<uint32> m_ShieldActors;
    uint32 m_FireSwordId;
    uint32 m_IceSwordId;
    Point m_GemPosition;
};
