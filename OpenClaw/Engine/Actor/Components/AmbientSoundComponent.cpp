#include "AmbientSoundComponent.h"

#include "../../Audio/Audio.h"
#include "../../Events/EventMgr.h"
#include "../../Events/Events.h"
#include "../../GameApp/BaseGameApp.h"
#include "../../Graphics2D/Image.h"
#include "../../Resource/Loaders/WavLoader.h"
#include "../../Scene/SceneNodes.h"
#include "../../UserInterface/HumanView.h"
#include "../Actor.h"

const char* AmbientSoundComponent::g_Name = "AmbientSoundComponent";

static const int FADE_TIME = 1000;
static const int SPOT_RANGE = 640;

//=====================================================================================================================
// Voci
//=====================================================================================================================

struct AmbientVoice
{
    shared_ptr<Mix_Chunk> pSound;
    int users = 0;
    int channel = -1;
    int level = 0;                                  // Da 0 a 100
    int fadeFrom = 0, fadeTo = 0, fadeTime = -1;    // fadeTime negativo: nessuna dissolvenza
    bool bStopAfterFade = false;
    const AmbientSoundComponent* pFader = NULL;     // Chi fa andare avanti la dissolvenza

    void SetLevel(int newLevel)
    {
        level = newLevel;
        if (channel != -1)
        {
            Mix_Volume(channel, (int)(Audio::PercentToGain(level) * MIX_MAX_VOLUME));
        }
    }

    void SetPan(int pan)
    {
        if (channel != -1)
        {
            Audio::SetChannelPan(channel, pan);
        }
    }

    void Play()
    {
        if (channel == -1)
        {
            channel = Mix_GroupAvailable(1);
            if (channel == -1)
            {
                return;
            }
            Mix_VolumeChunk(pSound.get(), MIX_MAX_VOLUME);
            channel = Mix_PlayChannel(channel, pSound.get(), -1);
            if (channel != -1 && !g_pApp->GetAudio()->IsSoundActive())
            {
                Mix_Pause(channel);
            }
        }
    }

    void Halt()
    {
        if (channel != -1)
        {
            Mix_HaltChannel(channel);
            channel = -1;
        }
        fadeTime = -1;
    }

    void Fade(int to, bool bStop, const AmbientSoundComponent* pOwner)
    {
        fadeFrom = level;
        fadeTo = to;
        fadeTime = 0;
        bStopAfterFade = bStop;
        pFader = pOwner;
    }

    void Update(uint32 msDiff)
    {
        if (fadeTime < 0)
        {
            return;
        }
        fadeTime = (std::min)(fadeTime + (int)msDiff, FADE_TIME);
        SetLevel(fadeFrom + (fadeTo - fadeFrom) * fadeTime / FADE_TIME);
        if (fadeTime == FADE_TIME)
        {
            fadeTime = -1;
            if (bStopAfterFade)
            {
                Halt();
            }
        }
    }
};

static std::map<std::string, AmbientVoice> s_Voices;

// Scrive quando i suoni si accendono e si spengono, solo se lo chiedono le prove
static void LogForTests(const char* what, const std::string& sound)
{
    static const bool s_bLogSounds = SDL_getenv("OPENCLAW_SOUND_LOG") != NULL;
    if (s_bLogSounds)
    {
        LOG("AMBIENTE " + std::string(what) + " " + sound);
    }
}

//=====================================================================================================================
// AmbientSoundComponent
//=====================================================================================================================

AmbientSoundComponent::AmbientSoundComponent() :
    m_Volume(100),
    m_bIsSpot(false),
    m_bIsAwake(false),
    m_Areas(),
    m_MinTimeOn(0),
    m_MaxTimeOn(0),
    m_MinTimeOff(0),
    m_MaxTimeOff(0),
    m_pVoice(NULL),
    m_bPlaying(false),
    m_bTimeOn(true),
    m_TimeLeft(0),
    m_bIsStopped(false)
{
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &AmbientSoundComponent::ActorEnteredBossAreaDelegate), EventData_Entered_Boss_Area::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &AmbientSoundComponent::BossFightEndedDelegate), EventData_Boss_Fight_Ended::sk_EventType);
}

// Ferma il suono quando l'attore sparisce
AmbientSoundComponent::~AmbientSoundComponent()
{
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &AmbientSoundComponent::ActorEnteredBossAreaDelegate), EventData_Entered_Boss_Area::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &AmbientSoundComponent::BossFightEndedDelegate), EventData_Boss_Fight_Ended::sk_EventType);

    if (m_pVoice && --m_pVoice->users == 0)
    {
        m_pVoice->Halt();
        s_Voices.erase(m_Sound);
    }
}

// Legge un riquadro dal file
static void ParseArea(SDL_Rect* pArea, TiXmlElement* pElem)
{
    if (pElem)
    {
        pElem->Attribute("x", &pArea->x);
        pElem->Attribute("y", &pArea->y);
        pElem->Attribute("width", &pArea->w);
        pElem->Attribute("height", &pArea->h);
    }
}

bool AmbientSoundComponent::VInit(TiXmlElement* pData)
{
    assert(pData);

    ParseValueFromXmlElem(&m_Sound, pData->FirstChildElement("Sound"));
    ParseValueFromXmlElem(&m_Volume, pData->FirstChildElement("SoundVolume"));
    ParseValueFromXmlElem(&m_bIsSpot, pData->FirstChildElement("IsSpot"));
    ParseValueFromXmlElem(&m_bIsAwake, pData->FirstChildElement("IsAwake"));
    ParseValueFromXmlElem(&m_Position, pData->FirstChildElement("Position"), "x", "y");
    ParseArea(&m_Areas[0], pData->FirstChildElement("Area"));
    ParseArea(&m_Areas[1], pData->FirstChildElement("SecondArea"));
    ParseValueFromXmlElem(&m_MinTimeOn, pData->FirstChildElement("MinTimeOn"));
    ParseValueFromXmlElem(&m_MaxTimeOn, pData->FirstChildElement("MaxTimeOn"));
    ParseValueFromXmlElem(&m_MinTimeOff, pData->FirstChildElement("MinTimeOff"));
    ParseValueFromXmlElem(&m_MaxTimeOff, pData->FirstChildElement("MaxTimeOff"));

    // Qualche livello chiede suoni che non esistono: li si salta
    shared_ptr<Mix_Chunk> pSound = WavResourceLoader::LoadAndReturnSound(m_Sound.c_str());
    if (pSound)
    {
        m_pVoice = &s_Voices[m_Sound];
        m_pVoice->pSound = pSound;
        m_pVoice->users++;
    }

    m_TimeLeft = Util::GetRandomNumber(m_MinTimeOff, (std::max)(m_MinTimeOff, m_MaxTimeOff));
    return true;
}

TiXmlElement* AmbientSoundComponent::VGenerateXml()
{
    return NULL;
}

int AmbientSoundComponent::GetLevel(int percent) const
{
    // Gli ambienti stanno sempre 15 punti sotto gli altri suoni
    int master = g_pApp->GetAudio()->GetSoundVolume();
    if (master > 5)
    {
        master -= 15;
    }
    const int level = percent * master / 100 * m_Volume / 100;
    return (std::max)(0, (std::min)(100, level));
}

// Vero se chi ascolta e' in una delle zone. Senza zone si sente ovunque
bool AmbientSoundComponent::IsHeard(const Point& listener) const
{
    if (m_Areas[0].w == 0 && m_Areas[0].h == 0)
    {
        return true;
    }
    for (const SDL_Rect& area : m_Areas)
    {
        if (listener.x > area.x && listener.x < area.x + area.w &&
            listener.y > area.y && listener.y < area.y + area.h)
        {
            return true;
        }
    }
    return false;
}

// Accende il suono, subito o alzandolo piano
void AmbientSoundComponent::Start(bool bFade)
{
    LogForTests("acceso", m_Sound);
    m_bPlaying = true;
    m_pVoice->Play();
    m_pVoice->SetPan(0);
    if (bFade)
    {
        m_pVoice->SetLevel(1);
        m_pVoice->Fade(GetLevel(100), false, this);
    }
    else
    {
        m_pVoice->fadeTime = -1;
        m_pVoice->SetLevel(GetLevel(100));
    }
}

// Spegne il suono, subito o abbassandolo piano
void AmbientSoundComponent::Stop(bool bFade)
{
    LogForTests("spento", m_Sound);
    m_bPlaying = false;
    if (bFade)
    {
        m_pVoice->Fade(0, true, this);
    }
    else
    {
        m_pVoice->Halt();
    }
}

// Suono che viene da un punto: piu' piano da lontano, a sinistra o a destra secondo dove sta
void AmbientSoundComponent::UpdateSpot(const Point& listener)
{
    const int dx = (int)m_Position.x - (int)listener.x;
    const int dy = (int)m_Position.y - (int)listener.y;
    if (abs(dx) > SPOT_RANGE || abs(dy) > SPOT_RANGE)
    {
        if (m_bPlaying)
        {
            Stop(false);
        }
        return;
    }

    if (!m_bPlaying)
    {
        Start(false);
    }
    const int distance = (int)sqrt((double)(dx * dx + dy * dy));
    const int pan = (std::min)(100, abs(dx) / 4);
    m_pVoice->SetLevel(GetLevel((std::max)(0, 100 - distance / 12)));
    m_pVoice->SetPan(dx < 0 ? -pan : pan);
}

void AmbientSoundComponent::UpdateTimed(uint32 msDiff)
{
    // All'inizio del livello conta come acceso ma tace: parte solo al giro dopo
    m_TimeLeft -= (int)msDiff;
    if (m_TimeLeft > 0)
    {
        return;
    }

    m_bTimeOn = !m_bTimeOn;
    if (m_bTimeOn)
    {
        m_TimeLeft = Util::GetRandomNumber(m_MinTimeOn, (std::max)(m_MinTimeOn, m_MaxTimeOn));
        if (!m_bPlaying)
        {
            Start(true);
        }
    }
    else
    {
        m_TimeLeft = Util::GetRandomNumber(m_MinTimeOff, (std::max)(m_MinTimeOff, m_MaxTimeOff));
        if (m_bPlaying)
        {
            Stop(true);
        }
    }
}

// A ogni giro decide se il suono si deve sentire, guardando dov'e' la telecamera
void AmbientSoundComponent::VUpdate(uint32 msDiff)
{
    if (!m_pVoice || m_bIsStopped)
    {
        return;
    }

    if (m_pVoice->pFader == this)
    {
        m_pVoice->Update(msDiff);
    }

    shared_ptr<CameraNode> pCamera = g_pApp->GetHumanView() ? g_pApp->GetHumanView()->GetCamera() : nullptr;
    if (!pCamera)
    {
        return;
    }
    const Point listener = pCamera->GetCenterPosition();
    // Finche' la telecamera non si avvicina la prima volta, il suono dorme
    if (!m_bIsAwake)
    {
        m_bIsAwake = fabs(m_Position.x - listener.x) <= (m_bIsSpot ? 800 : 1280) &&
            fabs(m_Position.y - listener.y) <= (m_bIsSpot ? 600 : 960);
        if (!m_bIsAwake)
        {
            return;
        }
    }

    if (!g_pApp->GetGameConfig()->ambientOn)
    {
        if (m_bPlaying)
        {
            Stop(false);
        }
        return;
    }

    if (m_bIsSpot)
    {
        UpdateSpot(listener);
    }
    else if (!IsHeard(listener))
    {
        if (m_bPlaying)
        {
            Stop(true);
        }
        m_bTimeOn = m_bTimeOn && m_MinTimeOn == 0 && m_MaxTimeOn == 0;
    }
    else if (m_MaxTimeOn > 0)
    {
        UpdateTimed(msDiff);
    }
    else if (!m_bPlaying)
    {
        Start(true);
    }
}

// Durante l'incontro col capo i suoni di sottofondo tacciono
void AmbientSoundComponent::ActorEnteredBossAreaDelegate(IEventDataPtr pEventData)
{
    m_bIsStopped = true;
    if (m_pVoice)
    {
        m_bPlaying = false;
        m_pVoice->Halt();
    }
}

// Se ha vinto il capo i suoni ricominciano
void AmbientSoundComponent::BossFightEndedDelegate(IEventDataPtr pEvent)
{
    if (!static_pointer_cast<EventData_Boss_Fight_Ended>(pEvent)->GetIsBossDead())
    {
        m_bIsStopped = false;
    }
}
