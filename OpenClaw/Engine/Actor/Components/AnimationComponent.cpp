#include "AnimationComponent.h"
#include "../Actor.h"
#include "../../GameApp/BaseGameApp.h"
#include "../../Resource/Loaders/AniLoader.h"
#include "RenderComponent.h"
#include "PositionComponent.h"

#include "RenderComponent.h"

const char* AnimationComponent::g_Name = "AnimationComponent";

AnimationComponent::AnimationComponent()
    :
    _currentAnimation(nullptr),
    m_PauseOnStart(false),
    m_PauseOnEnd(false)
{ }

AnimationComponent::~AnimationComponent()
{
    _animationMap.clear();
}

// Un'animazione di un personaggio: quale file, come si chiama, dove sta in memoria dopo la prima volta
struct AnimationToLoad
{
    std::string path;
    std::string key;
    std::weak_ptr<ResourceHandle> handle;
};

// I file dell'archivio non cambiano: l'elenco si prepara una volta per percorso
static std::vector<AnimationToLoad>& GetAnimationsToLoad(const char* pAnimationsPath)
{
    static std::map<std::string, std::vector<AnimationToLoad>> s_KnownPaths;
    auto known = s_KnownPaths.find(pAnimationsPath);
    if (known != s_KnownPaths.end())
    {
        return known->second;
    }

    std::vector<AnimationToLoad>& animations = s_KnownPaths[pAnimationsPath];
    for (const std::string& path : g_pApp->GetResourceCache()->Match(pAnimationsPath))
    {
        AnimationToLoad toLoad;
        toLoad.path = path;
        toLoad.key = StripPathAndExtension(path);
        animations.push_back(toLoad);
    }
    return animations;
}

// Prende l'animazione dalla memoria. Se non c'e' la legge e ricorda dove sta per la prossima volta
static WapAni* GetKnownAni(AnimationToLoad& toLoad)
{
    if (shared_ptr<ResourceHandle> pHandle = g_pApp->GetResourceCache()->Reuse(toLoad.handle))
    {
        if (shared_ptr<AniResourceExtraData> pData = std::static_pointer_cast<AniResourceExtraData>(pHandle->GetExtraData()))
        {
            return pData->GetAni();
        }
    }

    WapAni* pAni = AniResourceLoader::LoadAndReturnAni(toLoad.path.c_str());
    Resource resource(toLoad.path);
    toLoad.handle = g_pApp->GetResourceCache()->GetHandle(&resource);
    return pAni;
}

bool AnimationComponent::VInit(TiXmlElement* data)
{
    assert(data != nullptr);

    // Scorre i percorsi delle animazioni
    for (TiXmlElement* animPathElem = data->FirstChildElement("AnimationPath");
        animPathElem != nullptr; 
        animPathElem = animPathElem->NextSiblingElement("AnimationPath"))
    {
        const char* animationsPath = animPathElem->GetText();

        for (AnimationToLoad& toLoad : GetAnimationsToLoad(animationsPath))
        {
            const std::string& animPath = toLoad.path;
            const std::string& animNameKey = toLoad.key;
            WapAni* wapAni = GetKnownAni(toLoad);

            // Controlla che non sia gia' caricata
            if (_animationMap.count(animNameKey) > 0)
            {
                LOG_WARNING("Trying to load existing animation: " + animPath);
                continue;
            }

            std::shared_ptr<Animation> animation = Animation::CreateAnimation(wapAni, animNameKey.c_str(), animPath.c_str(), this);
            if (!animation)
            {
                LOG_ERROR("Could not create animation: " + animPath);
                return false;
            }

            _animationMap.insert(std::make_pair(animNameKey, animation));
        }
    }

    for (TiXmlElement* animElem = data->FirstChildElement("Animation");
        animElem != nullptr; 
        animElem = animElem->NextSiblingElement("Animation"))
    {
        if (!animElem->Attribute("type"))
        {
            LOG_WARNING("Animation element is missing type attribute.");
            continue;
        }

        std::string animType = animElem->Attribute("type");
        
        m_SpecialAnimationRequestList.push_back(animType);
    }

    for (TiXmlElement* pSpecialAnimElem = data->FirstChildElement("SpecialAnimation");
        pSpecialAnimElem != nullptr;
        pSpecialAnimElem = pSpecialAnimElem->NextSiblingElement("SpecialAnimation"))
    {
        SpecialAnimation specialAnim;

        DO_AND_CHECK(ParseValueFromXmlElem(&specialAnim.type, pSpecialAnimElem->FirstChildElement("Type")));
        DO_AND_CHECK(ParseValueFromXmlElem(&specialAnim.frameDuration, pSpecialAnimElem->FirstChildElement("FrameDuration")));
        DO_AND_CHECK(ParseValueFromXmlElem(&specialAnim.setPositionDelay, pSpecialAnimElem->FirstChildElement("HasPositionDelay")));

        m_SpecialAnimationList.push_back(specialAnim);
    }

    ParseValueFromXmlElem(&m_PauseOnStart, data->FirstChildElement("PauseOnStart"));
    ParseValueFromXmlElem(&m_PauseOnEnd, data->FirstChildElement("PauseOnEnd"));

    if (_animationMap.empty() && m_SpecialAnimationRequestList.empty() && m_SpecialAnimationList.empty())
    {
        LOG_WARNING("Animation map for animation component is empty. Actor type: " + std::string(data->Parent()->ToElement()->Attribute("Type")));
    }

    return true;
}

void AnimationComponent::VPostInit()
{
    shared_ptr<ActorRenderComponent> pRenderComponent = MakeStrongPtr(m_pOwner->GetComponent<ActorRenderComponent>());
    if (!pRenderComponent)
    {
        pRenderComponent = MakeStrongPtr(m_pOwner->GetComponent<HUDRenderComponent>());
    }
    if (!pRenderComponent)
    {
        LOG_ERROR("Actor has existing animation component but not render component. Actor: " + m_pOwner->GetName());
        assert(false && "Actor has to have render component");
    }
    m_pActorRenderComponent = pRenderComponent;

    // TODO: da togliere, e' difficile da capire e da mantenere
    for (const std::string& animType : m_SpecialAnimationRequestList)
    {
        if (animType.find("cycle") != std::string::npos)
        {
            std::string cycleDurationStr = animType;
            cycleDurationStr.erase(0, 5);
            int cycleDuration = std::stoi(cycleDurationStr);

            // Con una sola immagine non c'e' niente da animare
            if (pRenderComponent->GetImagesCount() <= 1)
            {
                //LOG("Skipping creating " + animType + " animation for: " + m_pOwner->GetName());
                continue;
            }

            std::shared_ptr<Animation> pCycleAnim = Animation::CreateAnimation(pRenderComponent->GetImagesCount(), cycleDuration, animType.c_str(), this);
            if (!pCycleAnim)
            {
                LOG_ERROR("Failed to create " + animType + " animation.");
                continue;
            }

            // L'attesa dipende dalla coordinata X
            shared_ptr<PositionComponent> pPositionComponent = m_pOwner->GetPositionComponent();
            if (!pPositionComponent)
            {
                LOG_ERROR("Actor is missing position component. Actor: " + m_pOwner->GetName());
                continue;
            }
            
            // TODO: rendere piu' generale la creazione delle animazioni speciali.
            // Questo caso vale solo per i pioli che spariscono, che hanno una loro attesa
            if (cycleDuration != 75 && cycleDuration != 50 && cycleDuration != 99)
            {
                srand(pPositionComponent->GetX());
                pCycleAnim->SetDelay(rand() % 1000);
            }

            _animationMap.insert(std::make_pair(animType, pCycleAnim));
        }
        else
        {
            LOG_WARNING("Unknown special animation type: " +     animType);
        }
    }

    for (const SpecialAnimation& specialAnim : m_SpecialAnimationList)
    {
        assert(specialAnim.type == "cycle" && "Currently supporting only cycle special animation");

        if (specialAnim.type == "cycle")
        {

            // Con una sola immagine non c'e' niente da animare
            if (pRenderComponent->GetImagesCount() <= 1)
            {
                //LOG("Skipping creating " + animType + " animation for: " + m_pOwner->GetName());
                continue;
            }

            std::shared_ptr<Animation> pCycleAnim = Animation::CreateAnimation(
                pRenderComponent->GetImagesCount(), 
                specialAnim.frameDuration, 
                specialAnim.type.c_str(), 
                this);
            if (!pCycleAnim)
            {
                LOG_ERROR("Failed to create " + specialAnim.type + " animation.");
                continue;
            }

            if (specialAnim.setPositionDelay)
            {
                // L'attesa dipende dalla coordinata X
                shared_ptr<PositionComponent> pPositionComponent = m_pOwner->GetPositionComponent();
                if (!pPositionComponent)
                {
                    LOG_ERROR("Actor is missing position component. Actor: " + m_pOwner->GetName());
                    continue;
                }

                srand(pPositionComponent->GetX());
                pCycleAnim->SetDelay(rand() % 1000);
            }

            _animationMap.insert(std::make_pair(specialAnim.type, pCycleAnim));
        }
    }

    if (_animationMap.empty())
    {
        //LOG_ERROR("No animations in animation component. Offending actor: " + m_pOwner->GetName());
        //assert(false && "No animations in AnimationComponent at all !");
    }

    if (!_animationMap.empty())
    {
        _currentAnimation = _animationMap.begin()->second;
    }

    if (m_PauseOnStart)
    {
        _currentAnimation->Pause();
    }
}

TiXmlElement* AnimationComponent::VGenerateXml()
{
    TiXmlElement* baseElement = new TiXmlElement(VGetName());

    //

    return baseElement;
}

// Manda avanti l'animazione
void AnimationComponent::VUpdate(uint32 msDiff)
{
    if (_currentAnimation)
    {
        _currentAnimation->Update(msDiff);
    }
}

bool AnimationComponent::SetAnimation(const std::string& animationName)
{
    if (animationName == _currentAnimation->GetName())
    {
        //LOG("Trying to set the same animation: " + animationName);
        return true;
    }
    //LOG("Setting animation: " + animationName);

    auto findIt = _animationMap.find(animationName);
    if (findIt == _animationMap.end())
    {
        LOG_WARNING("Could not find animation: " + animationName + " for actor: " + m_pOwner->GetName());
        return false;
    }

    //LOG("Setting anim: " + animationName);

    std::shared_ptr<Animation> pOldAnimation = _currentAnimation;
    std::shared_ptr<Animation> pNewAnimation = findIt->second;

    pNewAnimation->Reset();
    _currentAnimation = pNewAnimation;
    OnAnimationFrameStarted(_currentAnimation->GetCurrentAnimationFrame());

    // Una sola immagine da 0 ms serve solo a tenere il posto.
    // TODO: qualcuno ci conta e ne cambia la durata, per esempio PatrolStateComponent
    if (_currentAnimation->GetAnimFramesSize() == 1 &&
        _currentAnimation->GetCurrentAnimationFrame()->duration == 0)
    {
        //_currentAnimation->Pause();
    }

    if (pOldAnimation && pNewAnimation)
    {
        NotifyAnimationChanged(pOldAnimation.get(), pNewAnimation.get());
    }

    return true;
}

bool AnimationComponent::HasAnimation(std::string& animName)
{ 
    return (_animationMap.count(animName) > 0);
}

void AnimationComponent::PauseAnimation()
{
    // Chi ha una sola immagine non ha nessuna animazione
    if (!_currentAnimation)
    {
        return;
    }

    _currentAnimation->Pause();
    NotifyAnimationPaused(_currentAnimation.get());
}

// Riprende un'animazione in pausa
void AnimationComponent::ResumeAnimation()
{
    if (!_currentAnimation)
    {
        return;
    }

    _currentAnimation->Resume();
    NotifyAnimationResumed(_currentAnimation.get());
}

// Fa ricominciare l'animazione
void AnimationComponent::ResetAnimation()
{
    if (!_currentAnimation)
    {
        return;
    }

    _currentAnimation->Reset();
}

//-------------------------------------------------------------------------------------------------
// Chi segue l'animazione
//

void AnimationComponent::OnAnimationFrameFinished(AnimationFrame* frame)
{
    //if (!frame->eventName.empty())
    //{
        // Manda l'evento
    //}
}

void AnimationComponent::OnAnimationFrameStarted(AnimationFrame* frame)
{
    //if (!frame->eventName.empty())
    //{
        // Manda l'evento
    //}

    // Avvisa chi disegna di cambiare immagine
    shared_ptr<ActorRenderComponent> renderComponent = MakeStrongPtr(m_pActorRenderComponent);
    if (renderComponent)
    {
        renderComponent->SetImage(frame->imageName);
    }
    else
    {
        LOG_WARNING("Could not find render component for actor: " + m_pOwner->GetName());
    }
}

void AnimationComponent::OnAnimationFinished()
{

}

void AnimationComponent::OnAnimationFrameChanged(AnimationFrame* pLastFrame, AnimationFrame* pNewFrame)
{
    NotifyAnimationFrameChanged(_currentAnimation.get(), pLastFrame, pNewFrame);
}

void AnimationComponent::OnAnimationLooped()
{
    NotifyAnimationLooped(_currentAnimation.get());
}

// Avvisa che l'animazione e' all'ultimo fotogramma. Alcune si fermano li'
void AnimationComponent::OnAnimationAtLastFrame()
{
    NotifyAnimationAtLastFrame(_currentAnimation.get());

    if (m_PauseOnEnd)
    {
        _currentAnimation->Pause();
    }
}

void AnimationComponent::SetDelay(uint32 msDelay)
{
    _currentAnimation->SetDelay(msDelay);
}

void AnimationComponent::SetReverseAnimation(bool reverse)
{
    _currentAnimation->SetReverseAnim(reverse);
}

// Aggiunge un'animazione, falso se il nome c'e' gia'
bool AnimationComponent::AddAnimation(const std::string &animName, std::shared_ptr<Animation> &pAnim)
{
    if (_animationMap.find(animName) != _animationMap.end())
    {
        return false;
    }

    _animationMap[animName] = pAnim;

    return true;
}

//=====================================================================================================================
// AnimationSubject
//=====================================================================================================================

AnimationSubject::~AnimationSubject()
{
    m_AnimationObservers.clear();
}

// L'animazione e' arrivata in fondo e ricomincia
void AnimationSubject::NotifyAnimationLooped(Animation* pAnimation)
{
    for (AnimationObserver* pSubject : m_AnimationObservers)
    {
        if (pSubject)
        {
            pSubject->VOnAnimationLooped(pAnimation);
        }
    }
}

// L'animazione e' partita
void AnimationSubject::NotifyAnimationStarted(Animation* pAnimation)
{
    for (AnimationObserver* pSubject : m_AnimationObservers)
    {
        if (pSubject)
        {
            pSubject->VOnAnimationStarted(pAnimation);
        }
    }
}

// E' cambiato il fotogramma
void AnimationSubject::NotifyAnimationFrameChanged(Animation* pAnimation, AnimationFrame* pLastFrame, AnimationFrame* pNewFrame)
{
    for (AnimationObserver* pSubject : m_AnimationObservers)
    {
        if (pSubject)
        {
            pSubject->VOnAnimationFrameChanged(pAnimation, pLastFrame, pNewFrame);
        }
    }
}

// L'animazione e' in pausa
void AnimationSubject::NotifyAnimationPaused(Animation* pAnimation)
{
    for (AnimationObserver* pSubject : m_AnimationObservers)
    {
        if (pSubject)
        {
            pSubject->VOnAnimationPaused(pAnimation);
        }
    }
}

// L'animazione riparte dopo una pausa
void AnimationSubject::NotifyAnimationResumed(Animation* pAnimation)
{
    for (AnimationObserver* pSubject : m_AnimationObservers)
    {
        if (pSubject)
        {
            pSubject->VOnAnimationResumed(pAnimation);
        }
    }
}

// L'animazione e' all'ultimo fotogramma
void AnimationSubject::NotifyAnimationAtLastFrame(Animation* pAnimation)
{
    for (AnimationObserver* pSubject : m_AnimationObservers)
    {
        if (pSubject)
        {
            pSubject->VOnAnimationAtLastFrame(pAnimation);
        }
    }
}

// Si e' passati a un'altra animazione
void AnimationSubject::NotifyAnimationChanged(Animation* pOldAnimation, Animation* pNewAnimation)
{
    for (AnimationObserver* pSubject : m_AnimationObservers)
    {
        if (pSubject)
        {
            pSubject->VOnAnimationChanged(pOldAnimation, pNewAnimation);
        }
    }
}

// E' finita l'attesa prima dell'animazione
void AnimationSubject::NotifyAnimationEndedDelay(Animation* pOldAnimation)
{
    for (AnimationObserver* pSubject : m_AnimationObservers)
    {
        if (pSubject)
        {
            pSubject->VOnAnimationEndedDelay(pOldAnimation);
        }
    }
}

void AnimationSubject::AddObserver(AnimationObserver* pObserver)
{
    m_AnimationObservers.push_back(pObserver);
}

void AnimationSubject::RemoveObserver(AnimationObserver* pObserver)
{
    m_AnimationObservers.erase(std::remove(m_AnimationObservers.begin(), m_AnimationObservers.end(), pObserver), m_AnimationObservers.end());
}
