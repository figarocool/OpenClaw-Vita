#include "GameHUD.h"
#include "../GameApp/BaseGameApp.h"
#include "../GameApp/BaseGameLogic.h"
#include "../Actor/Actor.h"
#include "../Actor/Components/PositionComponent.h"
#include "../Resource/ResourceCache.h"
#include "../Scene/SceneNodes.h"
#include "../Resource/Loaders/PidLoader.h"
#include "../Graphics2D/Image.h"
#include "../UserInterface/HumanView.h"

#include <SDL2/SDL_ttf.h>

//=============================================================================
// Numeri e simboli sullo schermo:
//
// DURANTE IL GIOCO:
//
// "score"     - forziere in alto a sinistra
// "stopwatch" - cronometro sotto il forziere, di solito nascosto
// "health"    - cuore che batte in alto a destra
// "pistol"    - munizioni
// "magic"     - munizioni
// "dynamite"  - munizioni
// "lives"     - testa di Claw sotto le munizioni, in alto a destra
//=============================================================================

ScreenElementHUD::ScreenElementHUD()
    :
    m_IsVisible(true),
    m_Fps(0),
    m_pPositionTexture(NULL),
    m_pBossBarTexture(NULL)
{
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &ScreenElementHUD::BossHealthChangedDelegate), EventData_Boss_Health_Changed::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &ScreenElementHUD::BossFightEndedDelegate), EventData_Boss_Fight_Ended::sk_EventType);
}

// Smette di ascoltare gli eventi e libera le immagini
ScreenElementHUD::~ScreenElementHUD()
{
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &ScreenElementHUD::BossHealthChangedDelegate), EventData_Boss_Health_Changed::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &ScreenElementHUD::BossFightEndedDelegate), EventData_Boss_Fight_Ended::sk_EventType);

    m_HUDElementsMap.clear();

    SDL_DestroyTexture(m_pPositionTexture);
    SDL_DestroyTexture(m_pBossBarTexture);
}

// Carica le cifre di punti, orologio, salute, munizioni e vite
bool ScreenElementHUD::Initialize(SDL_Renderer* pRenderer, shared_ptr<CameraNode> pCamera)
{
    m_pRenderer = pRenderer;
    m_pCamera = pCamera;
    m_Digits.clear();

    for (uint32 i = 0; i < SCORE_NUMBERS_COUNT; i++)
    {
        m_ScoreNumbers[i] = PidResourceLoader::LoadAndReturnImage("/game/images/interface/scorenumbers/000.pid", g_pApp->GetCurrentPalette());
    }

    for (uint32 i = 0; i < STOPWATCH_NUMBERS_COUNT; i++)
    {
        m_StopwatchNumbers[i] = PidResourceLoader::LoadAndReturnImage("/game/images/interface/scorenumbers/000.pid", g_pApp->GetCurrentPalette());
    }

    for (uint32 i = 0; i < HEALTH_NUMBERS_COUNT; i++)
    {
        m_HealthNumbers[i] = PidResourceLoader::LoadAndReturnImage("/game/images/interface/healthnumbers/000.pid", g_pApp->GetCurrentPalette());
    }

    for (uint32 i = 0; i < AMMO_NUMBERS_COUNT; i++)
    {
        m_AmmoNumbers[i] = PidResourceLoader::LoadAndReturnImage("/game/images/interface/smallnumbers/000.pid", g_pApp->GetCurrentPalette());
    }

    for (uint32 i = 0; i < LIVES_NUMBERS_COUNT; i++)
    {
        m_LivesNumbers[i] = PidResourceLoader::LoadAndReturnImage("/game/images/interface/smallnumbers/000.pid", g_pApp->GetCurrentPalette());
    }

    UpdateFPS(0);

    return true;
}

void ScreenElementHUD::VOnLostDevice()
{

}

// Posizioni e distanze dei numeri, in punti dello schermo da 640x480
void ScreenElementHUD::VOnRender(uint32 msDiff)
{
    if (g_pApp->GetGameCheats()->monolith)
    {
        RenderMonolith();
    }

    Point scale = g_pApp->GetScale();
    int cameraWidth = m_pCamera->GetWidth();
    const int top = HumanView::GetGameAreaBorder();

    if (IsElementVisible("score"))
    {
        // Punti
        for (int i = 0; i < SCORE_NUMBERS_COUNT; i++)
        {
            SDL_Rect renderRect = { 30 + i * 11, top + 2, m_ScoreNumbers[i]->GetWidth(), m_ScoreNumbers[i]->GetHeight() };
            SDL_RenderCopy(m_pRenderer, m_ScoreNumbers[i]->GetTexture(), NULL, &renderRect);
        }
    }

    if (IsElementVisible("health"))
    {
        // Salute
        for (int i = 0; i < HEALTH_NUMBERS_COUNT; i++)
        {
            SDL_Rect renderRect = { 
                (int)(cameraWidth / scale.x) - 59 + i * 11 + m_HealthNumbers[i]->GetOffsetX(),
                top + 1 + m_HealthNumbers[i]->GetOffsetY(),
                m_HealthNumbers[i]->GetWidth(), 
                m_HealthNumbers[i]->GetHeight() };
            SDL_RenderCopy(m_pRenderer, m_HealthNumbers[i]->GetTexture(), NULL, &renderRect);
        }
    }

    if (IsElementVisible("pistol") || IsElementVisible("dynamite") || IsElementVisible("magic"))
    {
        // Munizioni
        for (int i = 0; i < AMMO_NUMBERS_COUNT; i++)
        {
            SDL_Rect renderRect = { 
                (int)(cameraWidth / scale.x) - 48 + i * 9 + m_AmmoNumbers[i]->GetOffsetX(), 
                top + 42 + m_AmmoNumbers[i]->GetOffsetY(), 
                m_AmmoNumbers[i]->GetWidth(), 
                m_AmmoNumbers[i]->GetHeight() };
            SDL_RenderCopy(m_pRenderer, m_AmmoNumbers[i]->GetTexture(), NULL, &renderRect);
        }
    }

    if (IsElementVisible("lives"))
    {
        // Vite
        for (int i = 0; i < LIVES_NUMBERS_COUNT; i++)
        {
            SDL_Rect renderRect = { 
                (int)(cameraWidth / scale.x) - 36 + i * (m_LivesNumbers[i]->GetWidth() + m_LivesNumbers[i]->GetOffsetX()),
                top + 69 + m_LivesNumbers[i]->GetOffsetY(),
                m_LivesNumbers[i]->GetWidth(), 
                m_LivesNumbers[i]->GetHeight() };
            SDL_RenderCopy(m_pRenderer, m_LivesNumbers[i]->GetTexture(), NULL, &renderRect);
        }
    }

    if (IsElementVisible("stopwatch"))
    {
        // Cronometro
        for (int i = 0; i < STOPWATCH_NUMBERS_COUNT; i++)
        {
            SDL_Rect renderRect = { 30 + i * 11, top + 36, m_StopwatchNumbers[i]->GetWidth(), m_StopwatchNumbers[i]->GetHeight() };
            SDL_RenderCopy(m_pRenderer, m_StopwatchNumbers[i]->GetTexture(), NULL, &renderRect);
        }
    }

    if (m_pPositionTexture)
    {
        SDL_Rect renderRect;
        SDL_QueryTexture(m_pPositionTexture, NULL, NULL, &renderRect.w, &renderRect.h);
        renderRect.x = 0;
        renderRect.y = (int)(m_pCamera->GetHeight() / scale.y - 28) - top;
        SDL_RenderCopy(m_pRenderer, m_pPositionTexture, NULL, &renderRect);
    }

    if (m_pBossBarTexture)
    {
        Point pos;
        Point windowSize = g_pApp->GetWindowSize();
        Point windowScale = g_pApp->GetScale();

        pos.Set(
            (((windowSize.x * 0.5) / windowScale.x) - 114),
            (windowSize.y / windowScale.y) - 33 - 3 - top);

        SDL_Rect renderRect;
        SDL_QueryTexture(m_pBossBarTexture, NULL, NULL, &renderRect.w, &renderRect.h);
        renderRect.x = pos.x;
        renderRect.y = pos.y;
        SDL_RenderCopy(m_pRenderer, m_pBossBarTexture, NULL, &renderRect);
    }
}

// Conta le immagini al secondo
void ScreenElementHUD::VOnUpdate(uint32 msDiff)
{
    static int msAccumulation = 0;
    static int framesAccumulation = 0;

    UpdateInfoLine();

    msAccumulation += msDiff;
    framesAccumulation++;
    if (msAccumulation > 1000)
    {
        UpdateFPS(framesAccumulation);
        msAccumulation = 0;
        framesAccumulation = 0;
    }
}

bool ScreenElementHUD::VOnEvent(SDL_Event& evt)
{
    return false;
}

void ScreenElementHUD::SetImageText(uint32 newValue, uint32 divider, shared_ptr<Image>* pField, uint32 fieldSize, const char* pResourcePrefix, int oneOffset)
{
    Digits& digits = m_Digits[pResourcePrefix];
    for (uint32 i = 0; i < fieldSize; i++)
    {
        uint32 num = (newValue / divider) % 10;
        shared_ptr<Image>& pDigit = digits.images[num];
        if (!pDigit)
        {
            const std::string resourcePath = pResourcePrefix + std::to_string(num) + ".pid";
            pDigit = PidResourceLoader::LoadAndReturnImage(resourcePath.c_str(), g_pApp->GetCurrentPalette());
        }
        pField[i] = pDigit;
        divider /= 10;

        if (num == 1)
        {
            // La cifra 1 e' piu' stretta delle altre
            pField[i]->SetOffset(oneOffset, 0);
        }
    }
}

void ScreenElementHUD::UpdateScore(uint32 newScore)
{
    SetImageText(newScore, 10000000, m_ScoreNumbers, SCORE_NUMBERS_COUNT, "/game/images/interface/scorenumbers/00");
}

// Cambia le cifre della salute, al massimo 999
void ScreenElementHUD::UpdateHealth(uint32 newHealth)
{
    if (newHealth > 999)
    {
        LOG_WARNING("Health was to be updated to: " + ToStr(newHealth) + ". Clamping to 999. This should be handled by logic before it got here !");
        newHealth = 999;
    }

    SetImageText(newHealth, 100, m_HealthNumbers, HEALTH_NUMBERS_COUNT, "/game/images/interface/healthnumbers/00", 1);
}

void ScreenElementHUD::ChangeAmmoType(AmmoType newAmmoType)
{
    
}

// Cambia le cifre delle munizioni
void ScreenElementHUD::UpdateAmmo(uint32 newAmmo)
{
    if (newAmmo > 99)
    {
        LOG_WARNING("Ammo was to be updated to: " + ToStr(newAmmo) + ". Clamping to 99. This should be handled by logic before it got here !");
        newAmmo = 99;
    }

    SetImageText(newAmmo, 10, m_AmmoNumbers, AMMO_NUMBERS_COUNT, "/game/images/interface/smallnumbers/00", 3);
}

// Cambia la cifra delle vite
void ScreenElementHUD::UpdateLives(uint32 newLives)
{
    if (newLives > 9)
    {
        LOG_WARNING("Lives were to be updated to: " + ToStr(newLives) + ". Clamping to 9. This should be handled by logic before it got here !");
        newLives = 9;
    }

    SetImageText(newLives, 1, m_LivesNumbers, LIVES_NUMBERS_COUNT, "/game/images/interface/smallnumbers/00");
}

void ScreenElementHUD::UpdateStopwatchTime(uint32 newTime)
{
    SetImageText(newTime, 100, m_StopwatchNumbers, STOPWATCH_NUMBERS_COUNT, "/game/images/interface/scorenumbers/00");
}

void ScreenElementHUD::UpdateFPS(uint32 newFPS)
{
    m_Fps = newFPS;
}

// La riga delle informazioni (MPFPS, MPOBJECTS, MPPOS, MPSTOPWATCH)
void ScreenElementHUD::UpdateInfoLine()
{
    const GlobalOptions* pOptions = g_pApp->GetGlobalOptions();
    const GameCheats* pCheats = g_pApp->GetGameCheats();
    BaseGameLogic* pLogic = g_pApp->GetGameLogic();

    std::string text;
    if (!pCheats->noInfo)
    {
        if (pOptions->showFps)
        {
            text += "Fps = " + ToStr(m_Fps) + " ";
        }
        if (pCheats->showObjects)
        {
            text += " Objs = " + ToStr(pLogic->GetActorCount()) + " ";
        }
        StrongActorPtr pClaw = pLogic->GetClawActor();
        if (pOptions->showPosition && pClaw)
        {
            const Point position = pClaw->GetPositionComponent()->GetPosition();
            text += " Pos = " + ToStr((int)position.x) + "," + ToStr((int)position.y) + " ";
        }
        if (pCheats->showTime)
        {
            const uint32 seconds = pLogic->GetLevelTime() / 1000;
            char buffer[32];
            snprintf(buffer, sizeof(buffer), " %u:%02u:%02u ", seconds / 3600, seconds / 60 % 60, seconds % 60);
            text += buffer;
        }
    }
    if (text == m_InfoText)
    {
        return;
    }

    m_InfoText = text;
    SDL_DestroyTexture(m_pPositionTexture);
    m_pPositionTexture = NULL;
    if (!text.empty())
    {
        SDL_Surface* pSurface = TTF_RenderText_Blended(g_pApp->GetConsoleFont(), text.c_str(), { 255, 255, 255, 255 });
        m_pPositionTexture = SDL_CreateTextureFromSurface(m_pRenderer, pSurface);
        SDL_FreeSurface(pSurface);
    }
}

// MPMONOLITH: marchi a scacchiera davanti al livello, si muovono un quarto della telecamera e al contrario
void ScreenElementHUD::RenderMonolith()
{
    shared_ptr<Image> pLogo = PidResourceLoader::LoadAndReturnImage("/GAME/IMAGES/MONOLITH/LOGO0.PID", g_pApp->GetCurrentPalette());
    if (!pLogo)
    {
        return;
    }
    const SDL_Rect camera = m_pCamera->GetCameraRect();
    const int w = pLogo->GetWidth(), h = pLogo->GetHeight();
    const int left = (int)floor((camera.x + camera.w / 2) * -0.25 - camera.w / 2);
    const int top = (int)floor((camera.y + camera.h / 2) * -0.25 - camera.h / 2);
    for (int row = (int)floor((double)top / h); row * h < top + camera.h; row++)
    {
        for (int col = (int)floor((double)left / w); col * w < left + camera.w; col++)
        {
            if (((row + col) & 1) == 0)
            {
                SDL_Rect rect = { col * w - left, row * h - top, w, h };
                SDL_RenderCopy(m_pRenderer, pLogo->GetTexture(), NULL, &rect);
            }
        }
    }
}

// Mostra o nasconde un pezzo della barra, falso se il nome non esiste
bool ScreenElementHUD::SetElementVisible(const std::string& element, bool visible)
{
    auto iter = m_HUDElementsMap.find(element);
    if (iter != m_HUDElementsMap.end())
    {
        iter->second->SetVisible(visible);
        return true;
    }

    return false;
}

// Vero se quel pezzo della barra si vede
bool ScreenElementHUD::IsElementVisible(const std::string& element)
{
    auto iter = m_HUDElementsMap.find(element);
    if (iter != m_HUDElementsMap.end())
    {
        return iter->second->IsVisible(NULL);
    }

    return false;
}

// Accorcia la barra rossa della vita del capo. A zero sparisce
void ScreenElementHUD::BossHealthChangedDelegate(IEventDataPtr pEvent)
{
    shared_ptr<EventData_Boss_Health_Changed> pCastEventData =
        static_pointer_cast<EventData_Boss_Health_Changed>(pEvent);

    if (pCastEventData->GetNewHealthLeft() <= 0)
    {
        SDL_DestroyTexture(m_pBossBarTexture);
        m_pBossBarTexture = NULL;
        return;
    }

    const int FULL_LENGTH = 226;

    int length = (int)(((float)pCastEventData->GetNewHealthPercentage() / 100.0f) * FULL_LENGTH);

    if (m_pBossBarTexture)
    {
        SDL_DestroyTexture(m_pBossBarTexture);
    }

    m_pBossBarTexture = Util::CreateSDLTextureRect(length, 7, COLOR_RED, m_pRenderer);
}

// Finita la battaglia sparisce la barra della vita del capo
void ScreenElementHUD::BossFightEndedDelegate(IEventDataPtr pEvent)
{
    if (m_pBossBarTexture)
    {
        SDL_DestroyTexture(m_pBossBarTexture);
        m_pBossBarTexture = NULL;
    }
}