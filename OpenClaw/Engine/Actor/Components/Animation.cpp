#include "Animation.h"
#include "AnimationComponent.h"
#include "../../Util/Util.h"

#include "PositionComponent.h"
#include "../Actor.h"

#include "../../Events/EventMgr.h"
#include "../../Events/Events.h"

Animation::Animation() :
    _name("Unknown"),
    _currentTime(0),
    _delay(0),
    _paused(false),
    _reversed(false),
    _isBeingReversed(false),
    m_pOwner(NULL)
{ }

Animation::~Animation()
{
}

// Animazione presa da un file ANI del gioco
std::shared_ptr<Animation> Animation::CreateAnimation(WapAni* wapAni, const char* animationName, const char* resourcePath, AnimationComponent* owner)
{
    std::shared_ptr<Animation> animation{new Animation()};
    if (!animation->Initialize(wapAni, animationName, resourcePath, owner))
    {
        return nullptr;
    }

    return animation;
}

// Animazione fatta con un elenco di fotogrammi
std::shared_ptr<Animation> Animation::CreateAnimation(const std::vector<AnimationFrame> &animFrames, const char* animName, AnimationComponent* owner)
{
    std::shared_ptr<Animation> animation{new Animation()};
    if (!animation->Initialize(animFrames, animName, owner))
    {
        return nullptr;
    }

    return animation;
}

// Animazione con fotogrammi numerati, tutti della stessa durata
std::shared_ptr<Animation> Animation::CreateAnimation(int numAnimFrames, int animFrameTime, const char* animName, AnimationComponent* owner)
{
    std::shared_ptr<Animation> animation{new Animation()};
    if (!animation->Initialize(numAnimFrames, animFrameTime, animName, owner))
    {
        return nullptr;
    }

    return animation;
}

bool Animation::Initialize(WapAni* wapAni, const char* animationName, const char* resourcePath, AnimationComponent* owner)
{
    _name = animationName;
    m_pOwner = owner;

    // Lo stesso file da' sempre gli stessi fotogrammi: si leggono la prima volta e poi si usano in comune
    static std::map<std::string, std::shared_ptr<std::vector<AnimationFrame>>> s_KnownFrames;
    auto known = s_KnownFrames.find(resourcePath);
    if (known != s_KnownFrames.end())
    {
        m_pFrames = known->second;
        _currentAnimationFrame = (*m_pFrames)[0];
        return true;
    }

    // Carica un'immagine dell'animazione dal file ANI
    uint32 numAnimFrames = wapAni->animationFramesCount;
    AniAnimationFrame* aniAnimFrames = wapAni->animationFrames;
    m_pFrames->reserve(numAnimFrames);
    for (uint32 frameIdx = 0; frameIdx < numAnimFrames; ++frameIdx)
    {
        AnimationFrame animFrame;
        animFrame.idx = frameIdx;
        animFrame.imageId = aniAnimFrames[frameIdx].imageFileId;
        animFrame.imageName = "frame" + Util::ConvertToThreeDigitsString(animFrame.imageId);
        animFrame.duration = aniAnimFrames[frameIdx].duration;
        animFrame.command = aniAnimFrames[frameIdx].command;
        animFrame.isStrike = aniAnimFrames[frameIdx].signal == 1;
        animFrame.signal = aniAnimFrames[frameIdx].signal;
         
        // Con questo segno l'animazione e' muta
        if (aniAnimFrames[frameIdx].eventFilePath != NULL &&
            wapAni->isMuted != 1)
        {
            std::string resourcePathStr(resourcePath);
            std::string soundPath(aniAnimFrames[frameIdx].eventFilePath);

            std::replace(soundPath.begin(), soundPath.end(), '_', '/');

            // Se nel percorso del suono c'e' "LEVEL", il numero del livello
            // si prende dal percorso dell'animazione
            if (soundPath.find("LEVEL/") != std::string::npos)
            {
                soundPath = soundPath.substr(soundPath.find("/"));

                // Toglie la "/" iniziale
                resourcePathStr.erase(0, 1);
                std::string rootDir = resourcePathStr.substr(0, resourcePathStr.find("/"));

                soundPath = "/" + rootDir + "/SOUNDS" + soundPath + ".WAV";
            }
            else
            {
                // Altrimenti diventa /[game|state|claw]/sounds/
                soundPath.insert(soundPath.find("/"), "/sounds");
                soundPath.insert(0, "/");
                soundPath += ".wav";
            }

            std::transform(soundPath.begin(), soundPath.end(), soundPath.begin(), ::tolower);

            //LOG("Sound: " + soundPath);

            animFrame.hasEvent = true;
            animFrame.eventName = soundPath;
        }
        else
        {
            animFrame.hasEvent = false;
            animFrame.eventName = "";
        }


        m_pFrames->push_back(animFrame);
    }

    if (m_pFrames->empty())
    {
        LOG_ERROR("Animation: " + _name + " has no animation frames");
        return false;
    }
    s_KnownFrames[resourcePath] = m_pFrames;

    _currentAnimationFrame = (*m_pFrames)[0];

    return true;
}

// Prepara l'animazione con i fotogrammi dati
bool Animation::Initialize(const std::vector<AnimationFrame> &animFrames, const char* animationName, AnimationComponent* owner)
{
    if (animFrames.empty())
    {
        LOG_ERROR("Animation: " + std::string(animationName) + " has no animation frames");
        return false;
    }

    _name = animationName;
    m_pOwner = owner;
    (*m_pFrames) = animFrames;

    _currentAnimationFrame = (*m_pFrames)[0];

    return true;
}

// Prepara i fotogrammi numerati, tutti della stessa durata
bool Animation::Initialize(int numAnimFrames, int animFrameTime, const char* animName, AnimationComponent* owner)
{
    m_pFrames->reserve(numAnimFrames);
    for (int frameIdx = 0; frameIdx < numAnimFrames; ++frameIdx)
    {
        AnimationFrame animFrame;
        animFrame.idx = frameIdx;
        animFrame.imageId = frameIdx + 1;
        animFrame.imageName = "frame" + Util::ConvertToThreeDigitsString(animFrame.imageId);
        animFrame.duration = animFrameTime;
        animFrame.hasEvent = false;
        animFrame.eventName = "";

        m_pFrames->push_back(animFrame);
    }
    _name = animName;
    m_pOwner = owner;

    if (m_pFrames->empty())
    {
        LOG_ERROR("Animation: " + _name + " has no animation frames");
        return false;
    }

    _currentAnimationFrame = (*m_pFrames)[0];

    return true;
}

void Animation::Update(uint32 msDiff)
{
    // A ogni immagine il conto dei millisecondi riparte da zero: cosi' 25 ms
    // sono sempre due sessantesimi. Se il gioco va piu' piano si fanno piu' passi, per non rallentare.
    const uint32 steps = (std::max)(1u, (msDiff + 8) / 17);
    for (uint32 i = 0; i < steps; i++)
    {
        Advance(msDiff / steps + (i < msDiff % steps ? 1 : 0));
    }
}

void Animation::Advance(uint32 msDiff)
{
    if (_paused)
    {
        return;
    }
    
    if (_delay > 0)
    {
        _delay -= msDiff;
        if (_delay > 0)
        {
            return;
        }
        else
        {
            m_pOwner->NotifyAnimationEndedDelay(this);
            msDiff = abs(_delay);
            _delay = 0;
        }
    }

    // Il suono della prima immagine parte qui, una volta sola. Quando l'animazione finisce e torna
    // all'inizio si aspetta il giro dopo: spesso chi la usa la cambia subito
    if (_firstFrameSound)
    {
        _firstFrameSound = false;
        if (_currentAnimationFrame.idx == 0 && _currentAnimationFrame.hasEvent)
        {
            PlayFrameSound(_currentAnimationFrame.eventName);
        }
    }

    // La prima immagine si vede adesso, il suo tempo parte dal prossimo fotogramma
    if (_justStarted)
    {
        _justStarted = _extraFrame;
        _extraFrame = false;
        return;
    }

    _currentTime += msDiff;

    // Questo fotogramma dura un solo passo, qualunque tempo ci sia scritto nel file,
    // poi l'animazione riparte dal secondo
    int32 currentFrameDuration =
        _currentAnimationFrame.command == ANI_FRAME_LOOP_TO_SECOND
            ? 0 : _currentAnimationFrame.duration;
    if (_currentTime >= currentFrameDuration)
    {
        _currentTime = 0;

        if (m_pOwner)
        {
            m_pOwner->OnAnimationFrameFinished(&_currentAnimationFrame);
        }

        SetNextFrame();
    }
}

// Torna al primo fotogramma
void Animation::Reset()
{
    _currentAnimationFrame = (*m_pFrames)[0];
    _delay = 0;
    _currentTime = 0;
    _paused = false;
    _justStarted = true;
    _extraFrame = false;
    _firstFrameSound = true;
}

void Animation::SetNextFrame()
{
    uint32 countAnimationFrames = m_pFrames->size();

    bool looped = false;
    // Alcune animazioni vanno avanti e indietro: 0,1,2,3,4,3,2,1,0,1...
    if (_reversed)
    {
        if (_currentAnimationFrame.idx == (m_pFrames->size() - 1))
        {
            _isBeingReversed = true;
            looped = true;
        }
        else if (_isBeingReversed && _currentAnimationFrame.idx == 0)
        {
            _isBeingReversed = false;
            looped = true;
        }
    }
    else
    {
        if (IsAtLastAnimFrame())
        {
            looped = true;
        }
        // Se la prossima immagine e' l'ultima
        else if (_currentAnimationFrame.idx + 2 == m_pFrames->size())
        {
            m_pOwner->OnAnimationAtLastFrame();
        }
    }

    int32 delta = 0;
    _isBeingReversed ? delta-- : delta++;

    uint32 nextFrameIdx = (_currentAnimationFrame.idx + delta) % countAnimationFrames;

    // Si riparte dal secondo fotogramma: il primo serve solo da ingresso e si vede una volta.
    // E' cosi' che Claw, quando cade, resta a sventolare senza rifare l'inizio
    if (!_reversed && countAnimationFrames > 1 &&
        _currentAnimationFrame.command == ANI_FRAME_LOOP_TO_SECOND)
    {
        nextFrameIdx = 1;
        looped = true;
    }

    AnimationFrame* lastAnimFrame = &(*m_pFrames)[_currentAnimationFrame.idx];
    _currentAnimationFrame = (*m_pFrames)[nextFrameIdx];

    m_pOwner->OnAnimationFrameStarted(&_currentAnimationFrame);

    m_pOwner->OnAnimationFrameChanged(lastAnimFrame, &_currentAnimationFrame);
    if (looped)
    {
        m_pOwner->OnAnimationLooped();
    }

    _firstFrameSound = _currentAnimationFrame.idx == 0;
    if (!_firstFrameSound && _currentAnimationFrame.hasEvent)
    {
        PlayFrameSound(_currentAnimationFrame.eventName);
    }
}

void Animation::PlayFrameSound(const std::string& sound)
{
    if (_muted)
    {
        return;
    }
    assert(m_pOwner && m_pOwner->m_pOwner && m_pOwner->m_pOwner->GetPositionComponent());

    //LOG("Sound: " + sound + ", Owner: " + m_pOwner->m_pOwner->GetName());

    // Senza posizione: si sente sempre al centro, finche' chi lo fa e' sveglio
    SoundInfo soundInfo(sound);
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
        new EventData_Request_Play_Sound(soundInfo)));
}