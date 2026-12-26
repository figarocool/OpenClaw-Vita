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
    _animationFrames.clear();
}

std::shared_ptr<Animation> Animation::CreateAnimation(WapAni* wapAni, const char* animationName, const char* resourcePath, AnimationComponent* owner)
{
    std::shared_ptr<Animation> animation{new Animation()};
    if (!animation->Initialize(wapAni, animationName, resourcePath, owner))
    {
        return nullptr;
    }

    return animation;
}

std::shared_ptr<Animation> Animation::CreateAnimation(const std::vector<AnimationFrame> &animFrames, const char* animName, AnimationComponent* owner)
{
    std::shared_ptr<Animation> animation{new Animation()};
    if (!animation->Initialize(animFrames, animName, owner))
    {
        return nullptr;
    }

    return animation;
}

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

    // Lo stesso file da' sempre gli stessi fotogrammi: si leggono la prima volta e poi si copiano
    static std::map<std::string, std::vector<AnimationFrame>> s_KnownFrames;
    auto known = s_KnownFrames.find(resourcePath);
    if (known != s_KnownFrames.end())
    {
        _animationFrames = known->second;
        _currentAnimationFrame = _animationFrames[0];
        return true;
    }

    // Load animation frame from WapAni
    uint32 numAnimFrames = wapAni->animationFramesCount;
    AniAnimationFrame* aniAnimFrames = wapAni->animationFrames;
    _animationFrames.reserve(numAnimFrames);
    for (uint32 frameIdx = 0; frameIdx < numAnimFrames; ++frameIdx)
    {
        AnimationFrame animFrame;
        animFrame.idx = frameIdx;
        animFrame.imageId = aniAnimFrames[frameIdx].imageFileId;
        animFrame.imageName = "frame" + Util::ConvertToThreeDigitsString(animFrame.imageId);
        animFrame.duration = aniAnimFrames[frameIdx].duration;
        animFrame.command = aniAnimFrames[frameIdx].unk1;
        animFrame.isStrike = aniAnimFrames[frameIdx].unk3 == 1;
        animFrame.signal = aniAnimFrames[frameIdx].unk3;
         
        // if pWapAni->unk0 == 1, then skip all sounds in this animation
        if (aniAnimFrames[frameIdx].eventFilePath != NULL &&
            wapAni->unk0 != 1)
        {
            std::string resourcePathStr(resourcePath);
            std::string soundPath(aniAnimFrames[frameIdx].eventFilePath);

            std::replace(soundPath.begin(), soundPath.end(), '_', '/');

            // If the sound path from ANI has "LEVEL" in it, then take the level number
            // from the animation resource path
            if (soundPath.find("LEVEL/") != std::string::npos)
            {
                soundPath = soundPath.substr(soundPath.find("/"));

                // Remove "/" at the beginning
                resourcePathStr.erase(0, 1);
                std::string rootDir = resourcePathStr.substr(0, resourcePathStr.find("/"));

                soundPath = "/" + rootDir + "/SOUNDS" + soundPath + ".WAV";
            }
            else
            {
                // Else just replace it with /[game|state|claw]/sounds/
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


        _animationFrames.push_back(animFrame);
    }

    if (_animationFrames.empty())
    {
        LOG_ERROR("Animation: " + _name + " has no animation frames");
        return false;
    }
    s_KnownFrames[resourcePath] = _animationFrames;

    _currentAnimationFrame = _animationFrames[0];

    return true;
}

bool Animation::Initialize(const std::vector<AnimationFrame> &animFrames, const char* animationName, AnimationComponent* owner)
{
    if (animFrames.empty())
    {
        LOG_ERROR("Animation: " + std::string(animationName) + " has no animation frames");
        return false;
    }

    _name = animationName;
    m_pOwner = owner;
    _animationFrames = animFrames;

    _currentAnimationFrame = _animationFrames[0];

    return true;
}

bool Animation::Initialize(int numAnimFrames, int animFrameTime, const char* animName, AnimationComponent* owner)
{
    _animationFrames.reserve(numAnimFrames);
    for (int frameIdx = 0; frameIdx < numAnimFrames; ++frameIdx)
    {
        AnimationFrame animFrame;
        animFrame.idx = frameIdx;
        animFrame.imageId = frameIdx + 1;
        animFrame.imageName = "frame" + Util::ConvertToThreeDigitsString(animFrame.imageId);
        animFrame.duration = animFrameTime;
        animFrame.hasEvent = false;
        animFrame.eventName = "";

        _animationFrames.push_back(animFrame);
    }
    _name = animName;
    m_pOwner = owner;

    if (_animationFrames.empty())
    {
        LOG_ERROR("Animation: " + _name + " has no animation frames");
        return false;
    }

    _currentAnimationFrame = _animationFrames[0];

    return true;
}

void Animation::Update(uint32 msDiff)
{
    // A ogni immagine il conto dei millisecondi riparte da zero, come nell'originale: cosi' 25 ms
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

    // A loop-to-second frame ignores its own duration and lasts one tick: the
    // original draws FALL.ANI's 282 for a single 16.7 ms frame despite the
    // 80 ms the file gives it, then jumps back to frame 1.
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

void Animation::Reset()
{
    _currentAnimationFrame = _animationFrames[0];
    _delay = 0;
    _currentTime = 0;
    _paused = false;
    _justStarted = true;
    _extraFrame = false;
    _firstFrameSound = true;
}

void Animation::SetNextFrame()
{
    uint32 countAnimationFrames = _animationFrames.size();

    bool looped = false;
    // Certain animations play in loop while being reversed - e.g.: 0,1,2,3,4,3,2,1,0,1,....
    if (_reversed)
    {
        if (_currentAnimationFrame.idx == (_animationFrames.size() - 1))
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
        // If next frame will be last
        else if (_currentAnimationFrame.idx + 2 == _animationFrames.size())
        {
            m_pOwner->OnAnimationAtLastFrame();
        }
    }

    int32 delta = 0;
    _isBeingReversed ? delta-- : delta++;

    uint32 nextFrameIdx = (_currentAnimationFrame.idx + delta) % countAnimationFrames;

    // A loop-to-second frame jumps to frame 1 rather than wrapping to 0, so
    // frame 0 is a lead-in that plays once and never comes round again. This is
    // what makes the original's fall cycle 278, then 280,281,282 for good --
    // measured by setting this command on other frames of the running
    // original's FALL.ANI and watching the cycle move with it.
    if (!_reversed && countAnimationFrames > 1 &&
        _currentAnimationFrame.command == ANI_FRAME_LOOP_TO_SECOND)
    {
        nextFrameIdx = 1;
        looped = true;
    }

    AnimationFrame* lastAnimFrame = &_animationFrames[_currentAnimationFrame.idx];
    _currentAnimationFrame = _animationFrames[nextFrameIdx];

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

    // Senza posizione: nell'originale si sente sempre al centro, finche' chi lo fa e' sveglio
    SoundInfo soundInfo(sound);
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
        new EventData_Request_Play_Sound(soundInfo)));
}