#ifndef __HAZARD_COMPONENTS_H__
#define __HAZARD_COMPONENTS_H__

#include "../ActorComponent.h"
#include "AnimationComponent.h"

class ActorRenderComponent;

// Trappola che aspetta, esegue la sua animazione e ferisce Claw nell'area del fotogramma in corso.
// Usata per laser (livello 11), geyser e bocche di lava (livello 14).
class TimedTrapComponent : public ActorComponent, public AnimationObserver
{
public:
    TimedTrapComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;
    virtual void VUpdate(uint32 msDiff) override;

    virtual void VOnAnimationLooped(Animation* pAnimation) override;
    virtual void VOnAnimationFrameChanged(Animation* pAnimation, AnimationFrame* pLastFrame, AnimationFrame* pNewFrame) override;

private:
    struct DamageArea { int left, top, right, bottom; };

    void StartWaiting(int delay);

    int m_StartDelay;
    int m_RepeatDelay;  // Minore di zero: l'animazione gira senza pause
    int m_Damage;
    std::map<int, DamageArea> m_DamageAreas; // Chiave: numero dell'immagine, -1 vale per tutte
    std::map<int, std::string> m_FrameSounds;

    bool m_bWaiting;
    int m_TimeLeft;
    bool m_bClawWasAlive;

    AnimationComponent* m_pAnimationComponent;
    ActorRenderComponent* m_pRenderComponent;
};

// Scoppio di una bomba: poco dopo l'inizio dell'animazione ferisce chi sta nel quadrato attorno
class BombBlastComponent : public ActorComponent
{
public:
    BombBlastComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;
    virtual TiXmlElement* VGenerateXml() override { return NULL; }
    virtual void VUpdate(uint32 msDiff) override;

    // bMirrored: la bomba andava verso destra, le zone si ribaltano
    void Start(int damage, int sourceActorId, bool bMirrored = false);

private:
    void Hurt(const SDL_Rect& area);

    int m_Delay;
    int m_Size;
    int m_Damage;
    bool m_bMirrored;
    SDL_Rect m_ContactArea; // Ferisce subito, dove la bomba ha toccato. Vuota: niente
    SDL_Rect m_BlastArea;   // Lo scoppio vero e proprio. Vuota: un quadrato di lato m_Size
    int m_SourceActorId;
};

// Tiene la cassa nel punto esatto indicato dal livello. Se si rompe quella sotto,
// le altre della pila cadono di un posto con un piccolo rimbalzo
class CrateStackComponent : public ActorComponent
{
public:
    CrateStackComponent();
    virtual ~CrateStackComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;
    virtual TiXmlElement* VGenerateXml() override { return NULL; }
    virtual void VUpdate(uint32 msDiff) override;

    bool IsStacked() const { return m_StackId >= 0; }

private:
    void LeaveStack();

    int m_StackId;      // -1: cassa da sola
    Point m_Place;
    double m_BaseY;     // Dove poggia la prima della pila
    double m_SpeedY;
};

// Nido di granchi (livello 7): quando Claw cammina nella sua zona si apre e ne lancia fuori alcuni.
// Meta' di loro tira bombe
class CrabNestComponent : public ActorComponent
{
public:
    CrabNestComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;
    virtual TiXmlElement* VGenerateXml() override { return NULL; }
    virtual void VUpdate(uint32 msDiff) override;

private:
    void PrepareCrab();
    void ThrowCrabs();

    SDL_Rect m_Area;
    int m_CrabCount;
    std::vector<StrongActorPtr> m_Crabs;    // Gia' nati, aspettano nascosti
    bool m_bOpening;
    bool m_bEmpty;
    AnimationComponent* m_pAnimationComponent;
};

// Mano che esce dalla lava e lancia una palla di fuoco quando Claw e' vicino (livello 14)
class LavaHandComponent : public ActorComponent, public AnimationObserver
{
public:
    LavaHandComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;
    virtual void VUpdate(uint32 msDiff) override;

    virtual void VOnAnimationLooped(Animation* pAnimation) override;
    virtual void VOnAnimationFrameChanged(Animation* pAnimation, AnimationFrame* pLastFrame, AnimationFrame* pNewFrame) override;

private:
    void StartThrow();
    void Hide();

    SDL_Rect m_TriggerArea;
    int m_Interval;
    int m_ThrowCount;

    bool m_bThrowing;
    int m_ThrowsLeft;
    int m_TimeSinceHidden;

    AnimationComponent* m_pAnimationComponent;
    ActorRenderComponent* m_pRenderComponent;
};

// Zona che fa tremare lo schermo quando Claw ci entra (livello 12)
class EarthquakeComponent : public ActorComponent
{
public:
    EarthquakeComponent() : m_CooldownLeft(0) { m_TriggerArea = { 0, 0, 0, 0 }; }

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;
    virtual void VUpdate(uint32 msDiff) override;

    static void PlayRandomSound();

private:
    SDL_Rect m_TriggerArea;
    int m_CooldownLeft;
};

// Stalattite. Quelle normali cadono quando Claw entra nella loro zona e tornano quando muore.
// Quelle sopra Re Aquatis (Order > 0) le fa cadere la crepa, una alla volta.
class StalactiteComponent : public ActorComponent, public AnimationObserver
{
public:
    StalactiteComponent();
    virtual ~StalactiteComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;
    virtual void VUpdate(uint32 msDiff) override;

    virtual void VOnAnimationLooped(Animation* pAnimation) override;

    void Fall();
    void ResetStalactite();
    bool IsHanging() const { return m_State == State_Hanging; }

    // Stalattite di Re Aquatis con quel numero, NULL se non c'e'
    static StalactiteComponent* FindBossStalactite(int order);

private:
    enum State { State_Hanging, State_Delay, State_Falling, State_Crumbling, State_Gone };

    SDL_Rect m_TriggerArea;
    int m_FallDelay;
    int m_Order;
    int m_Damage;

    State m_State;
    int m_TimeLeft;
    double m_Speed;
    double m_StopY;
    bool m_bClawWasDead;
    bool m_bHasHitClaw;
    Point m_StartPosition;

    AnimationComponent* m_pAnimationComponent;
    ActorRenderComponent* m_pRenderComponent;

    static std::vector<StalactiteComponent*> s_BossStalactites;
};

#endif
