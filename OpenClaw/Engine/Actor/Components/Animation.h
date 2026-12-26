#ifndef ANIMATION_H_
#define ANIMATION_H_

#include <vector>

#include "../../SharedDefines.h"
#include <libwap.h>

class Image;

// A frame's command field, `unk1` in libwap's AniAnimationFrame. Almost every
// frame in the game carries 0. Measured by patching the value in the running
// original's own frame records and watching which image it drew:
//
//   0  plain frame: play for its duration, and wrap to frame 0 at the end
//   7  play for a SINGLE tick whatever the stated duration, then jump to
//      frame 1 -- so frame 0 is a lead-in that only ever plays once
//   9  last frame of a one-shot animation: hold it, do not wrap
//
// 7 occurs exactly once in the whole game, on CLAW/ANIS/FALL.ANI's last frame,
// which is why Claw's fall settles into a 280,281,282-flash cycle and never
// shows 278 again. 9 is on the last frame of 44 of Claw's 54 animations;
// OpenClaw does not act on it, driving those from its own state machine
// instead, so it is recorded here but not yet used.
#define ANI_FRAME_PLAIN          0
#define ANI_FRAME_LOOP_TO_SECOND 7
#define ANI_FRAME_HOLD_LAST      9

struct AnimationFrame
{
    AnimationFrame()
    {
        imageId = 0;
        imageName = "";
        idx = 0;
        duration = 0;
        eventName = "";
        hasEvent = false;
        command = ANI_FRAME_PLAIN;
        isStrike = false;
        signal = 0;
    }

    uint32 imageId;
    std::string imageName;
    uint32 idx;
    uint32 duration;
    std::string eventName;
    bool hasEvent;
    uint32 command;
    // Il fotogramma in cui parte il colpo o il tiro
    bool isStrike;
    // Segno dell'originale: 1 colpo, 2 sparo, 3 si puo' sparare di nuovo, 4 carica della dinamite
    int signal;
};

// AnimationComponent and Animation are tightly coupled together
class AnimationComponent;
class Animation
{
public:
    // Il tempo della prima immagine conta gia' da questo fotogramma
    void CountFromNow() { _justStarted = false; }
    Animation();
    ~Animation();

    static std::shared_ptr<Animation> CreateAnimation(WapAni* wapAni, const char* animationName, const char* resourcePath, AnimationComponent* owner);
    static std::shared_ptr<Animation> CreateAnimation(const std::vector<AnimationFrame> &animFrames, const char* animName, AnimationComponent* owner);
    static std::shared_ptr<Animation> CreateAnimation(int numAnimFrames, int animFrameTime, const char* animName, AnimationComponent* owner);

    inline std::string GetName() const { return _name; }

    AnimationFrame* GetCurrentAnimationFrame() { return &_currentAnimationFrame; }

    void Update(uint32 msDiff);
    void Reset();
    void SetNextFrame();
    void SetAnimationFrame(int idx) { assert(idx < (int)m_pFrames->size()); _currentAnimationFrame = (*m_pFrames)[idx]; }

    // Riparte da un'immagine a meta', che si vede dal prossimo fotogramma
    void RestartFrom(int idx) { SetAnimationFrame(idx); _currentTime = 0; _justStarted = true; _extraFrame = true; }

    void SetMuted(bool muted) { _muted = muted; }
    void Pause() { _paused = true; }
    void Resume() { _paused = false; }
    void SetDelay(uint32 delay) { _delay = delay; }
    // Quanto tempo dell'immagine di adesso e' gia' passato
    void SetElapsed(int32 ms) { _currentTime = ms; }
    bool IsDelayed() const { return _delay > 0; }

    void SetReverseAnim(bool reverse) { _reversed = reverse; }
    // Mette le immagini in ordine contrario: l'animazione gira all'indietro
    void ReverseFrames()
    {
        std::vector<AnimationFrame>& frames = OwnFrames();
        std::reverse(frames.begin(), frames.end());
        for (size_t i = 0; i < frames.size(); i++)
        {
            frames[i].idx = (int)i;
        }
        SetAnimationFrame(0);
    }

    const std::vector<AnimationFrame>& GetAnimFrames() const { return (*m_pFrames); }
    uint32 GetAnimFramesSize() const { return m_pFrames->size(); }
    bool IsAtLastAnimFrame() const { return _currentAnimationFrame.idx + 1 == m_pFrames->size(); }
    bool IsAtFirstAnimFrame() const { return _currentAnimationFrame.idx == 0; }
    bool IsPaused() const { return _paused; }

    const AnimationComponent* GetOwnerComponent() const { return m_pOwner; }

private:
    void AddAnimationFrame(AnimationFrame& animFrame) { OwnFrames().push_back(animFrame); }
    void SetName(const char* name) { _name = name; }
    void SetOwner(AnimationComponent* owner) { assert(!m_pOwner && owner); m_pOwner = owner; }

    bool Initialize(WapAni* wapAni, const char* animationName, const char* resourcePath, AnimationComponent* owner);
    bool Initialize(const std::vector<AnimationFrame> &animFrames, const char* animationName, AnimationComponent* owner);
    bool Initialize(int numAnimFrames, int animFrameTime, const char* animName, AnimationComponent* owner);

    void Advance(uint32 msDiff);
    void PlayFrameSound(const std::string& sound);

    std::string _name;
    AnimationFrame _currentAnimationFrame;
    int32 _currentTime;
    int32 _delay;
    bool _paused;
    bool _justStarted = true;
    bool _extraFrame = false;
    bool _firstFrameSound = true;
    bool _muted = false;

    bool _reversed;
    bool _isBeingReversed;

    AnimationComponent* m_pOwner;

    // I fotogrammi sono in comune fra tutti i personaggi con la stessa animazione
    std::shared_ptr<std::vector<AnimationFrame>> m_pFrames = std::make_shared<std::vector<AnimationFrame>>();

    // Per cambiarli: se li usa anche qualcun altro prima se ne fa una copia
    std::vector<AnimationFrame>& OwnFrames()
    {
        if (m_pFrames.use_count() > 1)
        {
            m_pFrames = std::make_shared<std::vector<AnimationFrame>>(*m_pFrames);
        }
        return *m_pFrames;
    }
};

#endif