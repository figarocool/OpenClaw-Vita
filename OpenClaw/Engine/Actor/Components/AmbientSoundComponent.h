#ifndef __AMBIENT_SOUND_COMPONENT_H__
#define __AMBIENT_SOUND_COMPONENT_H__

#include "../../SharedDefines.h"
#include "../ActorComponent.h"

struct AmbientVoice;

// Suoni di ambiente, con le regole dell'originale. Tre tipi:
// - in tutto il livello
// - in una o due zone: entrando il suono cresce in un secondo, uscendo cala in un secondo
// - in un punto: piu' forte da vicino, spostato dal lato in cui si trova
// Quelli con i tempi si accendono e si spengono a caso.
// Chi usa lo stesso suono usa la stessa voce, quindi non si sente mai doppio.
class AmbientSoundComponent : public ActorComponent
{
public:
    AmbientSoundComponent();
    virtual ~AmbientSoundComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;
    virtual TiXmlElement* VGenerateXml() override;
    virtual void VUpdate(uint32 msDiff) override;

private:
    void ActorEnteredBossAreaDelegate(IEventDataPtr pEventData);
    void BossFightEndedDelegate(IEventDataPtr pEvent);

    bool IsHeard(const Point& listener) const;
    void UpdateSpot(const Point& listener);
    void UpdateTimed(uint32 msDiff);
    void Start(bool bFade);
    void Stop(bool bFade);
    int GetLevel(int percent) const;

    std::string m_Sound;
    int m_Volume;
    bool m_bIsSpot;
    bool m_bIsAwake;                // Falso finche' non ci si avvicina alla sua icona sulla mappa
    Point m_Position;
    SDL_Rect m_Areas[2];            // Vuote tutte e due: si sente ovunque
    int m_MinTimeOn, m_MaxTimeOn;   // Zero: non smette mai
    int m_MinTimeOff, m_MaxTimeOff;

    AmbientVoice* m_pVoice;
    bool m_bPlaying;
    bool m_bTimeOn;
    int m_TimeLeft;
    bool m_bIsStopped;
};

#endif //__AMBIENT_SOUND_COMPONENT_H__
