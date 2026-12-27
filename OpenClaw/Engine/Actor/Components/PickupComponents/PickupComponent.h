#ifndef __PICKUPCOMPONENT_H__
#define __PICKUPCOMPONENT_H__

#include "../../ActorComponent.h"
#include "../TriggerComponents/TriggerComponent.h"

//=====================================================================================================================
// PickupComponent - base di tutto cio' che si raccoglie
//=====================================================================================================================

class PositionComponent;
class ActorRenderComponent;
// Quello che hanno in comune tutti gli oggetti da raccogliere
class PickupComponent : public ActorComponent, public TriggerObserver
{
public:
    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* data) override;
    virtual void VPostInit() override;
    virtual TiXmlElement* VGenerateXml() override;

    virtual bool VOnApply(Actor* pActorWhoPickedThis) = 0;
    virtual void VOnActorEnteredTrigger(Actor* pActorWhoEntered, FixtureType triggerType) override;

    virtual void VUpdate(uint32 msDiff) override;

    PickupType GetPickupType() { return m_PickupType; }

protected:
    virtual bool VDelegateInit(TiXmlElement* data) { return true; }
    virtual void VCreateInheritedXmlElements(TiXmlElement* pBaseElement) = 0;

    // Vero se si prende guardando l'immagine invece che con la fisica
    virtual bool VUsesPickupArea() const { return true; }
    // Vero se ci riprova finche' Claw resta sopra (la vita, quando e' gia' piena)
    virtual bool VRetriesWhileInside() const { return false; }
    bool IsClawTouching();

    PickupType m_PickupType;
    std::string m_PickupSound;
    bool m_bPicked = false;

private:
    SDL_Rect m_PickupArea = { 0, 0, 0, 0 };   // La prima immagine, attorno al punto dell'oggetto
    bool m_bIsWide = true;                    // Si prende anche da un po' piu' lontano
    bool m_bClawInside = false;
};

//=====================================================================================================================
// TreasurePickupComponent
//=====================================================================================================================

class TreasurePickupComponent : public PickupComponent
{
public:
    TreasurePickupComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }
    virtual void VUpdate(uint32 msDiff) override;
    virtual void VPostInit() override;

    virtual bool VOnApply(Actor* pActorWhoPickedThis) override;

protected:
    virtual bool VDelegateInit(TiXmlElement* data) override;
    virtual void VCreateInheritedXmlElements(TiXmlElement* pBaseElement) override;

private:
    int32 m_ScorePoints;
    bool m_IsPickedUp;
    int m_FlyFrame = 0;
    int m_FlyTime = 0;
    int m_FlySpeedX = 0;    // Punti al secondo
    int m_FlySpeedY = 0;

    shared_ptr<PositionComponent> m_pPositionComponent;
    shared_ptr<ActorRenderComponent> m_pRenderComponent;
};

//=====================================================================================================================
// LifePickupComponent
//=====================================================================================================================

class LifePickupComponent : public PickupComponent
{
public:
    LifePickupComponent();

    static const char* g_Name;
    virtual const char* VGetName() const { return g_Name; }

    virtual bool VOnApply(Actor* pActorWhoPickedThis);

protected:
    virtual bool VDelegateInit(TiXmlElement* data);
    virtual void VCreateInheritedXmlElements(TiXmlElement* pBaseElement);

private:
    int32 m_NumLives;
};

//=====================================================================================================================
// HealthPickupComponent
//=====================================================================================================================

class HealthPickupComponent : public PickupComponent
{
protected:
    virtual bool VRetriesWhileInside() const override { return true; }

public:
    HealthPickupComponent();

    static const char* g_Name;
    virtual const char* VGetName() const { return g_Name; }

    virtual bool VOnApply(Actor* pActorWhoPickedThis);

protected:
    virtual bool VDelegateInit(TiXmlElement* data);
    virtual void VCreateInheritedXmlElements(TiXmlElement* pBaseElement);

private:
    int32 m_NumRestoredHealth;
};

//=====================================================================================================================
// TeleportPickupComponent
//=====================================================================================================================

class TeleportPickupComponent : public PickupComponent
{
public:
    TeleportPickupComponent();
    virtual ~TeleportPickupComponent();

    // Dove porta il passaggio verso il boss di questo livello. Falso se non c'e'
    static bool GetBossWarpDestination(Point& destination);

    static const char* g_Name;
    virtual const char* VGetName() const { return g_Name; }

    virtual bool VOnApply(Actor* pActorWhoPickedThis);

protected:
    virtual bool VDelegateInit(TiXmlElement* data);
    virtual void VCreateInheritedXmlElements(TiXmlElement* pBaseElement);

private:

    static TeleportPickupComponent* s_pBossWarp;

    bool m_bIsBossWarp;
    bool m_bIsPermanent;    // Resta anche dopo l'uso
    Point m_Destination;
};

//=====================================================================================================================
// PowerupPickupComponent
//=====================================================================================================================

class PowerupPickupComponent : public PickupComponent
{
public:
    PowerupPickupComponent();

    static const char* g_Name;
    virtual const char* VGetName() const { return g_Name; }

    virtual bool VOnApply(Actor* pActorWhoPickedThis);

protected:
    virtual bool VDelegateInit(TiXmlElement* data);
    virtual void VCreateInheritedXmlElements(TiXmlElement* pBaseElement);

private:
    PowerupType m_PowerupType;
    int32 m_PowerupDuration;
};

//=====================================================================================================================
// AmmoPickupComponent
//=====================================================================================================================

typedef std::vector<std::pair<AmmoType, int>> AmmoList;

// Munizioni: pallottole, magia, dinamite
class AmmoPickupComponent : public PickupComponent
{
public:
    AmmoPickupComponent();

    static const char* g_Name;
    virtual const char* VGetName() const { return g_Name; }

    virtual bool VOnApply(Actor* pActorWhoPickedThis);

protected:
    virtual bool VDelegateInit(TiXmlElement* data);
    virtual void VCreateInheritedXmlElements(TiXmlElement* pBaseElement);

private:
    AmmoList m_AmmoPickupList;
};

//=====================================================================================================================
// EndLevelPickupComponent
//=====================================================================================================================

// Maledizione: colpisce tutti gli avversari della gara
class CursePickupComponent : public PickupComponent
{
public:
    static const char* g_Name;
    virtual const char* VGetName() const { return g_Name; }

    virtual void VUpdate(uint32 msDiff) override;
    virtual bool VOnApply(Actor* pActorWhoPickedThis);

protected:
    virtual void VCreateInheritedXmlElements(TiXmlElement* pBaseElement) { }
};

// L'oggetto che finisce il livello: pezzo di mappa o gemma
class EndLevelPickupComponent : public PickupComponent
{
public:
    EndLevelPickupComponent();

    static const char* g_Name;
    virtual const char* VGetName() const { return g_Name; }

    virtual bool VOnApply(Actor* pActorWhoPickedThis);

protected:
    virtual bool VDelegateInit(TiXmlElement* data);
    virtual void VCreateInheritedXmlElements(TiXmlElement* pBaseElement);
};

#endif
