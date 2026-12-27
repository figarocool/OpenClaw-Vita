#include "RaceView.h"

#include "../Language/Language.h"
#include "Dialogs.h"
#include "HumanView.h"
#include "../Actor/Actor.h"
#include "../Actor/ActorTemplates.h"
#include "../Actor/Components/PositionComponent.h"
#include "../Actor/Components/RenderComponent.h"
#include "../Events/EventMgr.h"
#include "../Events/Events.h"
#include "../GameApp/BaseGameApp.h"
#include "../GameApp/BaseGameLogic.h"
#include "../Graphics2D/Image.h"
#include "../Network/Race.h"
#include "../Resource/Loaders/PidLoader.h"
#include "../Scene/Scene.h"
#include "../Scene/SceneNodes.h"

static const uint32 RACERS_NODE_ID = 0xFFFFFF00;
static const SDL_Color COLOR_CHAT = { 255, 255, 255, 255 };
static const SDL_Color COLOR_SHADOW = { 0, 0, 0, 255 };
static const size_t MAX_MESSAGE = 64 - 9;
static const uint32 MESSAGE_TIMEOUT = 10000;

static shared_ptr<Image> LoadImage(const std::string& path)
{
    return PidResourceLoader::LoadAndReturnImage(path.c_str(), g_pApp->GetCurrentPalette());
}

//=================================================================================================
// Gli avversari
//=================================================================================================

// Un nodo solo che disegna tutti i giocatori della gara, appena dietro Claw
class RacersSceneNode : public SceneNode
{
public:
    RacersSceneNode()
        :
        SceneNode(RACERS_NODE_ID, NULL, RenderPass_Actor, Point(0, 0), (int32)zIndexes::ClawActor - 2)
    {
    }

    virtual bool VIsVisible(Scene* pScene) const override { return true; }

    virtual void VRender(Scene* pScene) override
    {
        SDL_Renderer* pRenderer = pScene->GetRenderer();
        const SDL_Rect camera = pScene->GetCamera()->GetCameraRect();
        // Quattro immagini, una ogni cinque centesimi
        const int frame = SDL_GetTicks() / 50 % 4 + 1;
        for (const Race::Racer& racer : Race::Get().GetRacers())
        {
            if (Race::Get().IsSelf(racer))
            {
                StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor();
                if (pClaw)
                {
                    const Point position = pClaw->GetPositionComponent()->GetPosition();
                    DrawRibbon(pRenderer, racer.rank, (int)position.x - camera.x - 42, (int)position.y - camera.y - 48);
                }
                continue;
            }
            if (!racer.bVisible)
            {
                continue;
            }

            const int x = racer.x - camera.x;
            const int y = racer.y - 36 - camera.y;
            if (x < -200 || y < -200 || x > camera.w + 200 || y > camera.h + 200)
            {
                continue;
            }
            Draw(pRenderer, "/CLAW/IMAGES/RACER/RACER" + ToStr(frame) + ".PID", x, y, racer.bMirrored);
            DrawRibbon(pRenderer, racer.rank, x - 30, y);
            DrawName(pRenderer, racer.name, x, y - 24);

            char score[16];
            snprintf(score, sizeof(score), "%08d", racer.score);
            for (int i = 0; score[i] != 0 && i < 8; i++)
            {
                Draw(pRenderer, std::string("/GAME/IMAGES/INTERFACE/SMALLNUMBERS/00") + score[i] + ".PID", x - 28 + i * 8, y + 24);
            }
        }
    }

private:
    static void Draw(SDL_Renderer* pRenderer, const std::string& path, int x, int y, bool bMirrored = false)
    {
        shared_ptr<Image> pImage = LoadImage(path);
        if (!pImage)
        {
            return;
        }
        const int offsetX = bMirrored ? -pImage->GetOffsetX() : pImage->GetOffsetX();
        const SDL_Rect rect = { x - pImage->GetWidth() / 2 + offsetX, y - pImage->GetHeight() / 2 + pImage->GetOffsetY(),
            pImage->GetWidth(), pImage->GetHeight() };
        SDL_RenderCopyEx(pRenderer, pImage->GetTexture(), NULL, &rect, 0, NULL, bMirrored ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    }

    static void DrawRibbon(SDL_Renderer* pRenderer, int rank, int x, int y)
    {
        if (rank >= 1 && rank <= 4)
        {
            Draw(pRenderer, "/GAME/IMAGES/RIBBONS/" + ToStr(rank) + ".PID", x, y);
        }
    }

    static void DrawName(SDL_Renderer* pRenderer, const std::string& name, int x, int y)
    {
        // Le lettere del gioco nell'ordine delle loro immagini: maiuscole e minuscole sono uguali
        static const std::string LETTERS = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789,.!?=<>()[]@#$%^&*";
        const int left = x + 4 - (int)name.size() * 4;
        for (size_t i = 0; i < name.size(); i++)
        {
            const size_t letter = LETTERS.find((char)toupper((unsigned char)name[i]));
            if (letter != std::string::npos && letter > 0)
            {
                Draw(pRenderer, "/GAME/IMAGES/FONT/DF" + ToStr(letter) + ".PID", left + (int)i * 8, y);
            }
        }
    }
};

static weak_ptr<SceneNode> s_pRacersNode;
static bool s_bLevelCreated = false;

// Chiacchiera che si sta scrivendo
static bool s_bWriting = false;
static std::string s_Message;
static uint32 s_MessageTime = 0;

static void CloseMessage()
{
    s_bWriting = false;
    s_Message.clear();
}

static void WriteText(SDL_Renderer* pRenderer, const Point& scale, const std::string& text, int x, int y)
{
    DialogText::Render(pRenderer, scale, text, x + 1, y + 1, COLOR_SHADOW);
    DialogText::Render(pRenderer, scale, text, x, y, COLOR_CHAT);
}

// Spezza un messaggio lungo sulle parole
static void Wrap(const std::string& text, int maxWidth, const Point& scale, std::vector<std::string>& lines)
{
    std::string line, word;
    for (size_t i = 0; i <= text.size(); i++)
    {
        if (i < text.size() && text[i] != ' ')
        {
            word += text[i];
            continue;
        }
        const std::string longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && DialogText::GetWidth(longer, scale) > maxWidth)
        {
            lines.push_back(line);
            line = word;
        }
        else
        {
            line = longer;
        }
        word.clear();
    }
    lines.push_back(line);
}

namespace RaceView
{
    void OnLevelCreated(Scene* pScene)
    {
        CloseMessage();
        if (!Race::Get().IsRacing())
        {
            return;
        }
        // In gara i trucchi non valgono
        *const_cast<GameCheats*>(g_pApp->GetGameCheats()) = GameCheats();

        shared_ptr<SceneNode> pNode(new RacersSceneNode());
        pScene->AddChild(RACERS_NODE_ID, pNode);
        s_pRacersNode = pNode;
        s_bLevelCreated = true;
    }

    void Update(uint32 msDiff)
    {
        Race& race = Race::Get();
        race.OnUpdate(msDiff);
        if (!race.IsRacing())
        {
            return;
        }

        if (s_bLevelCreated && g_pApp->GetGameLogic()->GetGameState() == GameState_IngameRunning && !LevelUnrollProcess::IsRunning())
        {
            s_bLevelCreated = false;
            race.OnLevelLoaded();
        }

        // Il gioco disegna solo i nodi vicini all'inquadratura: questo la segue sempre
        if (shared_ptr<SceneNode> pNode = s_pRacersNode.lock())
        {
            const SDL_Rect camera = g_pApp->GetHumanView()->GetCamera()->GetCameraRect();
            pNode->VSetPosition(Point(camera.x + camera.w / 2, camera.y + camera.h / 2));
        }

        if (s_bWriting && SDL_GetTicks() - s_MessageTime > MESSAGE_TIMEOUT)
        {
            CloseMessage();
        }
    }

    void Render(SDL_Renderer* pRenderer)
    {
        const Race& race = Race::Get();
        if (!race.IsRacing() || g_pApp->GetGameLogic()->GetGameState() != GameState_IngameRunning || LevelUnrollProcess::IsRunning())
        {
            return;
        }

        if (race.IsWaiting())
        {
            static const char* const WAITING_IMAGE = "/GAME/IMAGES/MESSAGES/WAITING1.PID";
            shared_ptr<Image> pWaiting = Language::GetCaption(WAITING_IMAGE);
            if (!pWaiting)
            {
                pWaiting = LoadImage(WAITING_IMAGE);
            }
            if (pWaiting)
            {
                const Point size = g_pApp->GetWindowSizeScaled();
                const SDL_Rect rect = { ((int)size.x - pWaiting->GetWidth()) / 2, ((int)size.y - pWaiting->GetHeight()) / 2,
                    pWaiting->GetWidth(), pWaiting->GetHeight() };
                SDL_RenderCopy(pRenderer, pWaiting->GetTexture(), NULL, &rect);
            }
        }

        // Le scritte si disegnano alla grandezza vera dello schermo, cosi' restano nitide
        float oldScaleX, oldScaleY;
        SDL_RenderGetScale(pRenderer, &oldScaleX, &oldScaleY);
        SDL_RenderSetScale(pRenderer, 1.0f, 1.0f);
        const double factor = g_pApp->GetWindowSize().y / 480.0;
        const Point scale(factor, factor);

        int y = 64;
        for (const std::string& line : race.GetStatusLines())
        {
            WriteText(pRenderer, scale, line, 2, y);
            y += DialogText::GetHeight();
        }

        if (s_bWriting)
        {
            const bool bCursor = SDL_GetTicks() / 500 % 2 == 0;
            WriteText(pRenderer, scale, Tr("MESSAGE: ") + s_Message + (bCursor ? "_" : ""), 2, 130);
        }

        std::vector<std::string> lines;
        const std::deque<Race::News>& news = race.GetNews();
        for (size_t i = 0; i < news.size() && i < 4; i++)
        {
            Wrap(news[i].text, 318, scale, lines);
        }
        y = 480 - 60;
        for (size_t i = 0; i < lines.size() && i < 4; i++)
        {
            WriteText(pRenderer, scale, lines[i], 2, y);
            y += DialogText::GetHeight();
        }
        SDL_RenderSetScale(pRenderer, oldScaleX, oldScaleY);
    }

    bool OnEvent(SDL_Event& evt)
    {
        Race& race = Race::Get();
        if (!race.IsRacing())
        {
            return false;
        }

        if (evt.type == SDL_TEXTINPUT && s_bWriting)
        {
            if (s_Message.size() + strlen(evt.text.text) <= MAX_MESSAGE)
            {
                s_Message += evt.text.text;
            }
            s_MessageTime = SDL_GetTicks();
            return true;
        }
        if (evt.type != SDL_KEYDOWN)
        {
            return false;
        }

        const SDL_Keycode key = evt.key.keysym.sym;
        if (race.IsWaiting())
        {
            if (key == SDLK_ESCAPE && evt.key.repeat == 0)
            {
                Abort();
            }
            return true;
        }

        if (s_bWriting)
        {
            s_MessageTime = SDL_GetTicks();
            if (key == SDLK_RETURN || key == SDLK_KP_ENTER)
            {
                // Senza testo si chiude e basta. La tastiera della Vita manda prima il testo e poi Invio
                race.SendChat(s_Message);
                CloseMessage();
            }
            else if (key == SDLK_ESCAPE)
            {
                CloseMessage();
            }
            else if (key == SDLK_BACKSPACE && !s_Message.empty())
            {
                // Le lettere accentate sono fatte di piu' byte
                do
                {
                    const char last = s_Message[s_Message.size() - 1];
                    s_Message.erase(s_Message.size() - 1);
                    if (((unsigned char)last & 0xC0) != 0x80)
                    {
                        break;
                    }
                }
                while (!s_Message.empty());
            }
            return true;
        }

        if (evt.key.repeat != 0)
        {
            return false;
        }
        if (key == SDLK_RETURN || key == SDLK_KP_ENTER)
        {
            s_bWriting = true;
            s_Message.clear();
            s_MessageTime = SDL_GetTicks();
            SDL_StartTextInput();
            return true;
        }
        if (key >= SDLK_F2 && key <= SDLK_F8)
        {
            race.SendChat(race.GetSettings().macros[key - SDLK_F2]);
            return true;
        }
        return false;
    }

    void Abort()
    {
        CloseMessage();
        Race::Get().Leave();
        IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Enter_Menu()));
    }
}
