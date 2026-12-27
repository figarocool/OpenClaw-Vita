#include "UserInterface.h"
#include "Credits.h"
#include "Dialogs.h"
#include "GameDialogs.h"
#include "MenuEffects.h"
#include "RaceDialogs.h"
#include "Cutscene.h"

#include "../Graphics2D/Image.h"
#include "../Language/Language.h"
#include "../GameApp/BaseGameApp.h"
#include "../GameApp/BaseGameLogic.h"
#include "../GameApp/GameSaves.h"
#include "../Network/Race.h"
#include "../Resource/Loaders/PcxLoader.h"
#include "../Resource/Loaders/PngLoader.h"
#include "../Resource/Loaders/PidLoader.h"
#include "../Resource/ResourceMgr.h"
#include "../Audio/Audio.h"

#include <cctype>

std::map<std::string, MenuPage> g_StringToMenuPageEnumMap =
{
    { "MenuPage_Main",                          MenuPage_Main },
    { "MenuPage_SinglePlayer",                  MenuPage_SinglePlayer },
    { "MenuPage_Multiplayer",                   MenuPage_Multiplayer },
    { "MenuPage_ReplayMovies",                  MenuPage_ReplayMovies },
    { "MenuPage_Options",                       MenuPage_Options },
    { "MenuPage_Credits",                       MenuPage_Credits },
    { "MenuPage_Help",                          MenuPage_Help },
    { "MenuPage_QuitGame",                      MenuPage_QuitGame },
    { "MenuPage_Help_TouchScreen",              MenuPage_Help_TouchScreen },
    { "MenuPage_SinglePlayer_NewGame",          MenuPage_SinglePlayer_NewGame },
    { "MenuPage_SinglePlayer_LoadGame",         MenuPage_SinglePlayer_LoadGame },
    { "MenuPage_SinglePlayer_LoadCustomLevel",  MenuPage_SinglePlayer_LoadCustomLevel },
    { "MenuPage_SinglePlayer_SaveGame",         MenuPage_SinglePlayer_SaveGame },
    { "MenuPage_SinglePlayer_UploadScores",     MenuPage_SinglePlayer_UploadScores },
    { "MenuPage_SinglePlayer_LoadGame_Level1",  MenuPage_SinglePlayer_LoadGame_Level1 },
    { "MenuPage_SinglePlayer_LoadGame_Level2",  MenuPage_SinglePlayer_LoadGame_Level2 },
    { "MenuPage_SinglePlayer_LoadGame_Level3",  MenuPage_SinglePlayer_LoadGame_Level3 },
    { "MenuPage_SinglePlayer_LoadGame_Level4",  MenuPage_SinglePlayer_LoadGame_Level4 },
    { "MenuPage_SinglePlayer_LoadGame_Level5",  MenuPage_SinglePlayer_LoadGame_Level5 },
    { "MenuPage_SinglePlayer_LoadGame_Level6",  MenuPage_SinglePlayer_LoadGame_Level6 },
    { "MenuPage_SinglePlayer_LoadGame_Level7",  MenuPage_SinglePlayer_LoadGame_Level7 },
    { "MenuPage_SinglePlayer_LoadGame_Level8",  MenuPage_SinglePlayer_LoadGame_Level8 },
    { "MenuPage_SinglePlayer_LoadGame_Level9",  MenuPage_SinglePlayer_LoadGame_Level9 },
    { "MenuPage_SinglePlayer_LoadGame_Level10", MenuPage_SinglePlayer_LoadGame_Level10 },
    { "MenuPage_SinglePlayer_LoadGame_Level11", MenuPage_SinglePlayer_LoadGame_Level11 },
    { "MenuPage_SinglePlayer_LoadGame_Level12", MenuPage_SinglePlayer_LoadGame_Level12 },
    { "MenuPage_SinglePlayer_LoadGame_Level13", MenuPage_SinglePlayer_LoadGame_Level13 },
    { "MenuPage_SinglePlayer_LoadGame_Level14", MenuPage_SinglePlayer_LoadGame_Level14 },
    { "MenuPage_Options_EditPlayers",           MenuPage_Options_EditPlayers },
    { "MenuPage_Options_Difficulty",            MenuPage_Options_Difficulty },
    { "MenuPage_Options_Controls",              MenuPage_Options_Controls },
    { "MenuPage_Options_Display",               MenuPage_Options_Display },
    { "MenuPage_Options_Audio",                 MenuPage_Options_Audio },
    { "MenuPage_Multiplayer_LevelRacing",       MenuPage_Multiplayer_LevelRacing },
    { "MenuPage_Multiplayer_EditMacros",        MenuPage_Multiplayer_EditMacros },

    // Menu durante il gioco
    { "MenuPage_EndGame",                       MenuPage_EndGame },
    { "MenuPage_EndLife",                       MenuPage_EndLife }
};

std::map<std::string, SDL_Scancode> g_StringToSDLKeyCodeMap =
{
    { "Escape", SDL_SCANCODE_ESCAPE },
    { "Space",  SDL_SCANCODE_SPACE },
    { "Enter",  SDL_SCANCODE_RETURN },
    { "A", SDL_SCANCODE_A },
    { "B", SDL_SCANCODE_B },
    { "C", SDL_SCANCODE_C },
    { "D", SDL_SCANCODE_D },
    { "E", SDL_SCANCODE_E },
    { "F", SDL_SCANCODE_F },
    { "G", SDL_SCANCODE_G },
    { "H", SDL_SCANCODE_H },
    { "I", SDL_SCANCODE_I },
    { "J", SDL_SCANCODE_J },
    { "K", SDL_SCANCODE_K },
    { "L", SDL_SCANCODE_L },
    { "M", SDL_SCANCODE_M },
    { "N", SDL_SCANCODE_N },
    { "O", SDL_SCANCODE_O },
    { "P", SDL_SCANCODE_P },
    { "Q", SDL_SCANCODE_Q },
    { "R", SDL_SCANCODE_R },
    { "S", SDL_SCANCODE_S },
    { "T", SDL_SCANCODE_T },
    { "U", SDL_SCANCODE_U },
    { "V", SDL_SCANCODE_V },
    { "W", SDL_SCANCODE_W },
    { "X", SDL_SCANCODE_X },
    { "Y", SDL_SCANCODE_Y },
    { "Z", SDL_SCANCODE_Z },
    { "0", SDL_SCANCODE_0 },
    { "1", SDL_SCANCODE_1 },
    { "2", SDL_SCANCODE_2 },
    { "3", SDL_SCANCODE_3 },
    { "4", SDL_SCANCODE_4 },
    { "5", SDL_SCANCODE_5 },
    { "6", SDL_SCANCODE_6 },
    { "7", SDL_SCANCODE_7 },
    { "8", SDL_SCANCODE_8 },
    { "LeftArrow", SDL_SCANCODE_LEFT },
    { "RightArrow", SDL_SCANCODE_RIGHT },
};

std::map<std::string, MenuItemType> g_StringToMenuItemType =
{
    { "Text",       MenuItemType_Text },
    { "Button",     MenuItemType_Button },
    { "Slider",     MenuItemType_Slider },
    { "Image",      MenuItemType_Image },
    { "TextButton", MenuItemType_TextButton },
    { "KeyBinding", MenuItemType_KeyBinding },
};

// In pausa il gioco si scurisce annerendo un punto si' e uno no
static SDL_Texture* CreateCheckerTexture(SDL_Renderer* pRenderer, int width, int height)
{
    std::vector<uint32> pixels(width * height);
    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            pixels[y * width + x] = (x + y) % 2 == 0 ? 0 : 0xFF000000u;
        }
    }
    SDL_Texture* pTexture = SDL_CreateTexture(pRenderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, width, height);
    SDL_UpdateTexture(pTexture, NULL, pixels.data(), width * sizeof(uint32));
    SDL_SetTextureBlendMode(pTexture, SDL_BLENDMODE_BLEND);
    return pTexture;
}

// Il riquadro dello schermo, nelle misure del gioco
static SDL_Rect GetScreenRect()
{
    Point windowSize = g_pApp->GetWindowSize();
    Point scale = g_pApp->GetScale();
    int targetWidth = (int)(windowSize.x / scale.x);
    int targetHeight = (int)(windowSize.y / scale.y);

    return { 0, 0, targetWidth, targetHeight };
}

static shared_ptr<Image> TryLoadPcxImageFromXmlElement(TiXmlElement* pElem)
{
    if (pElem == NULL)
    {
        return nullptr;
    }

    std::string imagePath = pElem->GetText();
    // Non dovrebbe succedere
    assert(!imagePath.empty());

    return PcxResourceLoader::LoadAndReturnImage(imagePath.c_str(), true, { 0, 0, 0, 0 });
}

static shared_ptr<Image> LoadImageFromXmlElement(TiXmlElement* pElem)
{
    if (pElem == NULL)
    {
        return nullptr;
    }

    std::string imagePath = pElem->GetText();
    // Almeno 5 lettere, A.BCD: una per il nome, il punto e tre per il tipo
    if (imagePath.length() <= 5)
    {
        return nullptr;
    }

    if (shared_ptr<Image> pCaption = Language::GetCaption(imagePath))
    {
        return pCaption;
    }

    // In minuscolo, cosi' va bene qualunque nome
    std::transform(imagePath.begin(), imagePath.end(), imagePath.begin(), (int(*)(int)) std::tolower);

    // I PCX vengono tutti da CLAW.REZ.
    // Per le immagini nostre si usano PNG o JPEG
    std::string extension = imagePath.substr(imagePath.length() - 4);
    shared_ptr<Image> pImage;
    if (extension == ".pcx")
    {
        pImage = PcxResourceLoader::LoadAndReturnImage(imagePath.c_str(), true, { 0, 0, 0, 0 });
    }
    else if (extension == ".png")
    {
        pImage = PngResourceLoader::LoadAndReturnImage(imagePath.c_str());
    }
    else if (extension == ".pid")
    {
        pImage = PidResourceLoader::LoadAndReturnImage(imagePath.c_str(), g_pApp->GetCurrentPalette());
    }
    else if (extension == ".jpg")
    {
        assert(false && "Unsupported");
    }
    else if (extension == ".jpeg")
    {
        assert(false && "Unsupported");
    }

    return pImage;
}

// Dal testo dell'XML al tipo di voce
static MenuItemType StringToMenuItemTypeEnum(const std::string& str)
{
    if (str == "Text")
    {
        return MenuItemType_Text;
    }
    else if (str == "Button")
    {
        return MenuItemType_Button;
    }
    else if (str == "Slider")
    {
        return MenuItemType_Slider;
    }
    
    LOG_ERROR("Conflicting string: " + str);
    assert(false && "Unknown menu item type string");

    return MenuItemType_None;
}

// Dal testo dell'XML alla pagina del menu
static MenuPage StringToMenuPageEnum(const std::string& str)
{
    auto findIt = g_StringToMenuPageEnumMap.find(str);
    if (findIt == g_StringToMenuPageEnumMap.end())
    {
        LOG_ERROR("Conflicting string: " + str);
        assert(false && "Unknown menu page string");
    }

    return findIt->second;
}

// Dal testo dell'XML al tasto
static SDL_Scancode StringToSDLKeycode(const std::string& str)
{
    auto findIt = g_StringToSDLKeyCodeMap.find(str);
    if (findIt == g_StringToSDLKeyCodeMap.end())
    {
        LOG_ERROR("Conflicting string: " + str);
        assert(false && "Unknown hotkey string");
    }

    return findIt->second;
}

// Dal testo dell'XML allo stato della voce
static MenuItemState StringToMenuItemStateEnum(const std::string& str)
{
    if (str == "Active")
    {
        return MenuItemState_Active;
    }
    else if (str == "Disabled")
    {
        return MenuItemState_Disabled;
    }
    else if (str == "Inactive")
    {
        return MenuItemState_Inactive;
    }

    LOG_ERROR("Conflicting string: " + str);
    assert(false && "Unknown menu item state string");

    return MenuItemState_None;
}

// Dal testo dell'XML al tipo di voce
static MenuItemType StringToMenuItemType(const std::string& str)
{
    auto findIt = g_StringToMenuItemType.find(str);
    if (findIt == g_StringToMenuItemType.end())
    {
        LOG_ERROR("Conflicting string: " + str);
        assert(false && "Unknown menu item type");
    }

    return findIt->second;
}

static IEventDataPtr XmlElemToGeneratedEvent(TiXmlElement* pElem)
{
    if (pElem == NULL)
    {
        return nullptr;
    }

    IEventDataPtr pEventData;
    std::string eventType;
    ParseValueFromXmlElem(&eventType, pElem->FirstChildElement("Type"));
    if (eventType == "SwitchPage")
    {
        std::string pageName;
        ParseValueFromXmlElem(&pageName, pElem->FirstChildElement("PageName"));

        pEventData.reset(new EventData_Menu_SwitchPage(pageName));
    }
    else if (eventType == "OpenDialog")
    {
        std::string dialogName;
        ParseValueFromXmlElem(&dialogName, pElem->FirstChildElement("DialogName"));

        pEventData.reset(new EventData_Open_Dialog(dialogName));
    }
    else if (eventType == "LoadGame")
    {
        bool isNewGame;
        int levelNumber, checkpointNumber;
        ParseValueFromXmlElem(&isNewGame, pElem->FirstChildElement("IsNewGame"));
        ParseValueFromXmlElem(&levelNumber, pElem->FirstChildElement("LevelNumber"));
        ParseValueFromXmlElem(&checkpointNumber, pElem->FirstChildElement("CheckpointNumber"));

        pEventData.reset(new EventData_Menu_LoadGame(levelNumber, isNewGame, checkpointNumber));
        //pEventData.reset(new EventData_Finished_Level());
    }
    else if (eventType == "PlayCutscene")
    {
        int movie;
        ParseValueFromXmlElem(&movie, pElem->FirstChildElement("Movie"));

        pEventData.reset(new EventData_Play_Cutscene(std::vector<int>(1, movie),
            IEventDataPtr(new EventData_Enter_Menu())));
    }
    else if (eventType == "ShowMessage")
    {
        std::string text;
        ParseValueFromXmlElem(&text, pElem->FirstChildElement("Text"));
        pEventData.reset(new EventData_Show_Message("=" + text));
    }
    else if (eventType == "NotImplemented")
    {
        pEventData.reset(new EventData_Show_Message("NotImplemented"));
    }
    else if (eventType == "RestoreDefaultKeyBindings")
    {
        pEventData.reset(new EventData_Restore_Default_Key_Bindings());
    }
    else if (eventType == "QuitGame")
    {
        pEventData.reset(new EventData_Quit_Game());
    }
    else if (eventType == "ChangeSoundEnabled")
    {
        bool isEnabled;
        bool isMusic;
        ParseValueFromXmlElem(&isEnabled, pElem->FirstChildElement("IsEnabled"));
        ParseValueFromXmlElem(&isMusic, pElem->FirstChildElement("IsMusic"));

        pEventData.reset(new EventData_Sound_Enabled_Changed(isEnabled, isMusic));
    }
    else if (eventType == "ChangeFullscreenEnabled")
    {
        bool isEnabled;
        if (!ParseValueFromXmlElem(&isEnabled, pElem->FirstChildElement("IsEnabled")))
        {
            LOG_ERROR("No IsEnabled defined in ChangeFullscreenEnabled event !");
            return nullptr;
        }

        pEventData.reset(new EventData_Fullscreen_Changed(isEnabled));
    }
    else if (eventType == "ChangeOption")
    {
        std::string option;
        int delta = 0;
        ParseValueFromXmlElem(&option, pElem->FirstChildElement("Option"));
        ParseValueFromXmlElem(&delta, pElem->FirstChildElement("Delta"));

        pEventData.reset(new EventData_Change_Menu_Option(option, delta));
    }
    else if (eventType == "ModifyMenuItemVisibility")
    {
        std::string menuItemName;
        bool isVisible;
        ParseValueFromXmlElem(&menuItemName, pElem->FirstChildElement("MenuItemName"));
        ParseValueFromXmlElem(&isVisible, pElem->FirstChildElement("IsVisible"));

        pEventData.reset(new EventData_Menu_Modifiy_Item_Visibility(menuItemName, isVisible));
    }
    else if (eventType == "PlaySound")
    {
        std::string soundName;
        int volume = 100;
        bool isMusic;
        int loops = 0;
        ParseValueFromXmlElem(&soundName, pElem->FirstChildElement("SoundName"));
        ParseValueFromXmlElem(&volume, pElem->FirstChildElement("Volume"));
        ParseValueFromXmlElem(&isMusic, pElem->FirstChildElement("IsMusic"));
        ParseValueFromXmlElem(&loops, pElem->FirstChildElement("Loops"));

        SoundInfo soundInfo(soundName);
        soundInfo.soundVolume = volume;
        soundInfo.isMusic = isMusic;
        soundInfo.loops = loops;
        pEventData.reset(new EventData_Request_Play_Sound(soundInfo));
    }
    else if (eventType == "ModifyMenuItemState")
    {
        std::string menuItemName;
        std::string menuItemState;
        ParseValueFromXmlElem(&menuItemName, pElem->FirstChildElement("MenuItemName"));
        ParseValueFromXmlElem(&menuItemState, pElem->FirstChildElement("State"));

        pEventData.reset(new EventData_Menu_Modify_Item_State(menuItemName, menuItemState));
    }
    else if (eventType == "ModifyVolume")
    {
        int deltaVolume;
        if (!ParseValueFromXmlElem(&deltaVolume, pElem->FirstChildElement("DeltaVolume")))
        {
            LOG_ERROR("No delta volume defined in ModifyVolume event !");
            return nullptr;
        }
        bool isMusic;
        if (!ParseValueFromXmlElem(&isMusic, pElem->FirstChildElement("IsMusic")))
        {
            LOG_ERROR("No sound specification (sound X music) defined in ModifyVolume event !");
            return nullptr;
        }

        pEventData.reset(new EventData_Set_Volume(deltaVolume, true, isMusic));
    }
    else if (eventType == "ResumeGame")
    {
        pEventData.reset(new EventData_IngameMenu_Resume_Game());
    }
    else if (eventType == "EndLife")
    {
        pEventData.reset(new EventData_IngameMenu_End_Life());
    }
    else if (eventType == "EndGame")
    {
        pEventData.reset(new EventData_IngameMenu_End_Game());
    }
    else
    {
        return nullptr;
    }

    return pEventData;
}

Point g_MenuScale = Point(1.0, 1.0);

// Le voci sono disposte sul menu da 640x480
static const int MENU_WIDTH = 640;
static const double MENU_CENTERING_TOLERANCE = 100.0;

// Altezza delle voci di testo nel menu da 640x480
static const int MENU_TEXT_FONT_SIZE = 15;
static const SDL_Color MENU_TEXT_COLOR_INACTIVE = { 210, 200, 180, 255 };
static const SDL_Color MENU_TEXT_COLOR_ACTIVE = { 255, 210, 40, 255 };
static const SDL_Color MENU_TEXT_COLOR_CAPTURING = { 255, 90, 60, 255 };

// Carattere della console aperto nella grandezza che si vede davvero, cosi' il testo
// non e' sfocato. Si riapre quando cambia l'ingrandimento del menu.
static TTF_Font* GetMenuTextFont()
{
    static TTF_Font* s_pFont = NULL;
    static int s_FontSize = 0;

    int fontSize = max(1, (int)(MENU_TEXT_FONT_SIZE * g_MenuScale.y + 0.5));
    if (s_pFont != NULL && s_FontSize == fontSize)
    {
        return s_pFont;
    }

    // Quello vecchio non si chiude: le voci confrontano i puntatori per sapere se devono
    // rifare il testo, e uno nuovo potrebbe avere lo stesso indirizzo. Succede di rado.
    s_pFont = TTF_OpenFont(g_pApp->GetGameConfig()->consoleFontName.c_str(), fontSize);
    s_FontSize = fontSize;
    if (s_pFont == NULL)
    {
        LOG_ERROR("Failed to open menu font: " + std::string(TTF_GetError()));
        // Riserva, ingrandita
        return g_pApp->GetConsoleFont();
    }

    return s_pFont;
}

// Scrive in bianco: il colore si da' dopo, all'immagine
static SDL_Texture* CreateMenuTextTexture(SDL_Renderer* pRenderer, const std::string& text)
{
    TTF_Font* pFont = GetMenuTextFont();
    if (pFont == NULL || text.empty())
    {
        return NULL;
    }

    SDL_Surface* pSurface = TTF_RenderUTF8_Blended(pFont, text.c_str(), { 255, 255, 255, 255 });
    if (pSurface == NULL)
    {
        LOG_WARNING("Failed to render menu text: " + text);
        return NULL;
    }

    SDL_Texture* pTexture = SDL_CreateTextureFromSurface(pRenderer, pSurface);
    SDL_FreeSurface(pSurface);

    return pTexture;
}

// Grandezza dell'immagine nel menu da 640x480
static Point GetMenuTextSize(SDL_Texture* pTexture)
{
    if (pTexture == NULL)
    {
        return Point(0, MENU_TEXT_FONT_SIZE);
    }

    int width, height;
    SDL_QueryTexture(pTexture, NULL, NULL, &width, &height);

    return Point(width / g_MenuScale.x, height / g_MenuScale.y);
}

//-----------------------------------------------------------------------------
//
// ScreenElementMenu
//
//-----------------------------------------------------------------------------

ScreenElementMenu::ScreenElementMenu(SDL_Renderer* pRenderer)
    :
    m_pRenderer(pRenderer),
    m_bIsVisible(true),
    m_MenuType(MenuType_None)
{
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &ScreenElementMenu::SwitchPageDelegate), EventData_Menu_SwitchPage::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &ScreenElementMenu::OpenDialogDelegate), EventData_Open_Dialog::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &ScreenElementMenu::ModifyMenuItemVisibilityDelegate), EventData_Menu_Modifiy_Item_Visibility::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &ScreenElementMenu::ModifyMenuItemStateDelegate), EventData_Menu_Modify_Item_State::sk_EventType);
}

// Smette di ascoltare gli eventi
ScreenElementMenu::~ScreenElementMenu()
{
    m_MenuPageMap.clear();

    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &ScreenElementMenu::SwitchPageDelegate), EventData_Menu_SwitchPage::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &ScreenElementMenu::OpenDialogDelegate), EventData_Open_Dialog::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &ScreenElementMenu::ModifyMenuItemVisibilityDelegate), EventData_Menu_Modifiy_Item_Visibility::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &ScreenElementMenu::ModifyMenuItemStateDelegate), EventData_Menu_Modify_Item_State::sk_EventType);

    if (m_MenuType == MenuType_IngameMenu)
    {
        IEventMgr::Get()->VRemoveListener(MakeDelegate(
            this, &ScreenElementMenu::IngameMenuResumeGameDelegate), EventData_IngameMenu_Resume_Game::sk_EventType);
        IEventMgr::Get()->VRemoveListener(MakeDelegate(
            this, &ScreenElementMenu::IngameMenuEndLifeDelegate), EventData_IngameMenu_End_Life::sk_EventType);
        IEventMgr::Get()->VRemoveListener(MakeDelegate(
            this, &ScreenElementMenu::IngameMenuEndGameDelegate), EventData_IngameMenu_End_Game::sk_EventType);
    }
}

void ScreenElementMenu::VOnUpdate(uint32 msDiff)
{
    // La gara non si ferma per nessuno
    if (m_bIsVisible && m_MenuType == MenuType_IngameMenu && !Race::Get().IsRacing())
    {
        if (g_pApp && g_pApp->GetGameLogic())
        {
            g_pApp->GetGameLogic()->SetRunning(false);
        }
    }

    if (m_pEffects)
    {
        m_pEffects->Update(msDiff);
    }
    if (m_pCredits)
    {
        m_pCredits->Update(msDiff);
    }

    if (m_MenuType == MenuType_MainMenu)
    {
        if (m_pEffects && m_pEffects->IsBusy() && RaceDialogs::IsWaitingToShow())
        {
            m_pEffects->Skip();
        }
        RaceDialogs::Update();
        DialogStack::Get().Update(msDiff);
    }

    assert(m_pActiveMenuPage);
    m_pActiveMenuPage->VOnUpdate(msDiff);
}

// Fa partire gli effetti del menu
void ScreenElementMenu::OnEnter(bool bNew)
{
    if (m_pEffects)
    {
        m_pEffects->Enter(bNew);
    }
}

shared_ptr<ScreenElementMenu> ScreenElementMenu::Recreate(TiXmlElement* pMenuData)
{
    shared_ptr<ScreenElementMenu> pMenu(new ScreenElementMenu(m_pRenderer));
    if (!pMenu->Initialize(pMenuData, false))
    {
        return nullptr;
    }
    for (MenuPage page : m_OpenedPages)
    {
        // Le voci scelte nelle pagine da cui si e' passati
        const std::string activeItem = m_MenuPageMap[page]->GetActiveItemName();
        pMenu->m_pActiveMenuPage = pMenu->m_MenuPageMap[page];
        pMenu->m_pActiveMenuPage->OnPageLoaded();
        pMenu->m_pActiveMenuPage->ActivateItem(activeItem);
    }
    pMenu->m_OpenedPages = m_OpenedPages;
    pMenu->m_bIsVisible = m_bIsVisible;
    // Musica, Claw e monete continuano da dove sono
    pMenu->m_pEffects = m_pEffects;
    return pMenu;
}

void ScreenElementMenu::VOnRender(uint32 msDiff)
{
    // Il menu NON usa l'ingrandimento di SDL
    SDL_RenderSetScale(m_pRenderer, 1.0f, 1.0f);

    assert(m_pBackground != nullptr);
    assert(m_pBackground->GetTexture() != NULL);

    // Della pagina si vede solo la parte gia' srotolata
    int left = 0, right = MENU_WIDTH;
    const bool bPageVisible = !m_pEffects || m_pEffects->GetVisiblePart(left, right);
    if (m_pEffects && m_pEffects->IsBusy())
    {
        const SDL_Rect clip = { (int)(left * g_MenuScale.x), 0, (int)((right - left) * g_MenuScale.x), (int)(480 * g_MenuScale.y) };
        SDL_SetRenderDrawColor(m_pRenderer, 0, 0, 0, 255);
        SDL_RenderClear(m_pRenderer);
        SDL_RenderSetClipRect(m_pRenderer, &clip);
    }

    if (bPageVisible)
    {
        SDL_Rect backgroundRect = GetScreenRect();
        if (m_pEffects && m_pEffects->IsTitleVisible())
        {
            if (Image* pTitle = m_pEffects->GetTitle())
            {
                SDL_RenderCopy(m_pRenderer, pTitle->GetTexture(), &backgroundRect, NULL);
            }
        }
        else
        {
            SDL_RenderCopy(m_pRenderer, m_pBackground->GetTexture(), &backgroundRect, NULL);

            assert(m_pActiveMenuPage);
            m_pActiveMenuPage->VOnRender(msDiff);
            if (m_pCredits)
            {
                m_pCredits->Render(g_MenuScale);
            }
        }
    }

    if (m_pEffects)
    {
        SDL_RenderSetClipRect(m_pRenderer, NULL);
    }

    if (m_pEffects && (m_pEffects->IsBusy() || !IsFullPage(m_OpenedPages.back())))
    {
        SDL_Rect items, chosen;
        const bool bNarrow = m_pActiveMenuPage->GetChoiceRects(items, chosen);
        m_pEffects->Render(g_MenuScale, items, chosen, bNarrow);
        if (m_MenuType == MenuType_MainMenu && !m_pEffects->IsBusy())
        {
            DialogStack::Get().Render(m_pRenderer, g_MenuScale);
        }
        m_pEffects->RenderCursor(g_MenuScale);
    }

    // Rimette l'ingrandimento
    Point scale = Point(g_pApp->GetGameConfig()->scale, g_pApp->GetGameConfig()->scale);
    SDL_RenderSetScale(m_pRenderer, (float)scale.x, (float)scale.y);
}

bool ScreenElementMenu::VOnEvent(SDL_Event& evt)
{
    // Durante il titolo e la pergamena un tasto serve solo ad andare avanti
    if (m_pEffects && m_pEffects->IsBusy())
    {
        if ((evt.type == SDL_KEYDOWN && evt.key.repeat == 0) || evt.type == SDL_MOUSEBUTTONDOWN)
        {
            m_pEffects->Skip();
            return true;
        }
        return false;
    }

    if (m_MenuType == MenuType_MainMenu && DialogStack::Get().OnEvent(evt, g_MenuScale))
    {
        return true;
    }

    if (m_pCredits && m_pCredits->OnEvent(evt, g_MenuScale))
    {
        return true;
    }

    return m_pActiveMenuPage->VOnEvent(evt);
}

void ScreenElementMenu::VSetVisible(bool visible)
{
    if (visible == m_bIsVisible)
    {
        return;
    }

    if (visible)
    {
        if (g_pApp && g_pApp->GetGameLogic() && !Race::Get().IsRacing())
        {
            g_pApp->GetGameLogic()->SetRunning(false);
        }

        if (!m_MenuEnterSound.empty())
        {
            // Fa partire la musica
            SoundInfo soundInfo(m_MenuEnterSound);
            IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
                new EventData_Request_Play_Sound(soundInfo)));
        }

        // Usare l'evento SwitchPage?
        m_pActiveMenuPage = m_MenuPageMap[m_DefaultMenuPage];
        m_OpenedPages.assign(1, m_DefaultMenuPage);
        m_pActiveMenuPage->OnPageLoaded();
    }
    else
    {
        if (g_pApp && g_pApp->GetGameLogic())
        {
            g_pApp->GetGameLogic()->SetRunning(true);
        }
    }

    m_bIsVisible = visible;
}

bool ScreenElementMenu::Initialize(TiXmlElement* pElem, bool bStartMusic)
{
    assert(m_pRenderer != NULL);

    std::string menuTypeStr;
    DO_AND_CHECK(ParseValueFromXmlElem(&menuTypeStr, pElem->FirstChildElement("MenuType")));
    if (menuTypeStr == "MenuType_MainMenu")
    {
        m_MenuType = MenuType_MainMenu;
    }
    else if (menuTypeStr == "MenuType_IngameMenu")
    {
        m_MenuType = MenuType_IngameMenu;
    }
    
    assert(m_MenuType != MenuType_None);

    if (m_MenuType == MenuType_IngameMenu)
    {
        IEventMgr::Get()->VAddListener(MakeDelegate(
            this, &ScreenElementMenu::IngameMenuResumeGameDelegate), EventData_IngameMenu_Resume_Game::sk_EventType);
        IEventMgr::Get()->VAddListener(MakeDelegate(
            this, &ScreenElementMenu::IngameMenuEndLifeDelegate), EventData_IngameMenu_End_Life::sk_EventType);
        IEventMgr::Get()->VAddListener(MakeDelegate(
            this, &ScreenElementMenu::IngameMenuEndGameDelegate), EventData_IngameMenu_End_Game::sk_EventType);
    }

    std::string defaultMenuPageName;
    ParseValueFromXmlElem(&defaultMenuPageName, pElem->FirstChildElement("StartingPage"));
    m_DefaultMenuPage = StringToMenuPageEnum(defaultMenuPageName);

    //
    // ---------- Immagine di sfondo ----------
    //
    std::string backgroundImagePath;
    ParseValueFromXmlElem(&backgroundImagePath, pElem->FirstChildElement("BackgroundImage"));

    // Per ora e' arrangiato
    if (backgroundImagePath == "IngameMenuBackground")
    {
#ifdef VITA
        // Lo schermo della Vita non e' un multiplo esatto: la scacchiera farebbe delle righe
        m_pBackground = shared_ptr<Image>(new Image(Util::CreateSDLTextureRect(640, 480, COLOR_BLACK, m_pRenderer, 127)));
#else
        const SDL_Rect screen = GetScreenRect();
        m_pBackground = shared_ptr<Image>(new Image(CreateCheckerTexture(m_pRenderer, screen.w, screen.h)));
#endif
    }
    else
    {
        m_pBackground = Language::GetCaption(backgroundImagePath);
        if (!m_pBackground)
        {
            m_pBackground = PcxResourceLoader::LoadAndReturnImage(backgroundImagePath.c_str());
        }
    }
    assert(m_pBackground != nullptr);

    //
    // ---------- Musica di sottofondo ----------
    //
    std::string backgroundMusicPath;
    ParseValueFromXmlElem(&backgroundMusicPath, pElem->FirstChildElement("BackgroundMusic"));

    if (!backgroundMusicPath.empty() && bStartMusic)
    {
        // Fa partire la musica
        SoundInfo soundInfo(backgroundMusicPath);
        soundInfo.loops = -1;
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
            new EventData_Request_Play_Sound(soundInfo)));
    }

    //
    // ---------- Suono all'apertura del menu ----------
    //
    ParseValueFromXmlElem(&m_MenuEnterSound, pElem->FirstChildElement("MenuEnterSound"));

    // Carica tutte le pagine
    for (TiXmlElement* pMenuPageElem = pElem->FirstChildElement("MenuPage");
        pMenuPageElem != NULL;
        pMenuPageElem = pMenuPageElem->NextSiblingElement("MenuPage"))
    {
        std::string pageName;
        ParseValueFromXmlElem(&pageName, pMenuPageElem->FirstChildElement("PageName"));
        assert(!pageName.empty());
        MenuPage pageType = StringToMenuPageEnum(pageName);

        shared_ptr<ScreenElementMenuPage> pPage(new ScreenElementMenuPage(m_pRenderer));
        if (!pPage->Initialize(pMenuPageElem))
        {
            LOG_ERROR("Could not initialize menu page: " + pageName);
            return false;
        }

        m_MenuPageMap.insert(std::make_pair(pageType, pPage));
    }

    m_pActiveMenuPage = m_MenuPageMap[m_DefaultMenuPage];
    m_OpenedPages.assign(1, m_DefaultMenuPage);
    assert(m_pActiveMenuPage != nullptr);

    // Lo sfondo occupa tutto lo schermo:
    // da li' si ricava l'ingrandimento (quello solito qui non va bene)
    Point windowSize = g_pApp->GetWindowSize();
    g_MenuScale.Set(windowSize.x / MENU_WIDTH, windowSize.y / 480.0);

    m_pEffects.reset(new MenuEffects(m_pRenderer, m_MenuType != MenuType_MainMenu));

    return true;
}

void ScreenElementMenu::SwitchPageDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Menu_SwitchPage> pCastEventData = 
        static_pointer_cast<EventData_Menu_SwitchPage>(pEventData);

    const MenuPage newPage = StringToMenuPageEnum(pCastEventData->GetNewPageName());
    if (m_MenuPageMap.find(newPage) == m_MenuPageMap.end())
    {
        LOG_ERROR("Could not switch to page: " + pCastEventData->GetNewPageName() + ", Probably not implemented yet");
        return;
    }

    const MenuPage oldPage = m_OpenedPages.back();
    if (!IsFullPage(newPage) && !IsFullPage(oldPage))
    {
        ShowPage(newPage);
        return;
    }
    // Da e verso le pagine intere si passa con la pergamena
    auto getFolder = [](MenuPage page) { return page == MenuPage_Credits ? "CREDITS" : page == MenuPage_Help ? "HELP" : "MENU"; };
    if (m_pCredits)
    {
        m_pCredits->Stop();
    }
    m_pEffects->ChangePage(getFolder(oldPage), getFolder(newPage),
        [this, newPage]()
        {
            ShowPage(newPage);
            m_pCredits.reset(newPage == MenuPage_Credits ? new Credits(m_pRenderer) : NULL);
        },
        [this]()
        {
            if (m_pCredits)
            {
                m_pCredits->Start();
            }
        });
}

bool ScreenElementMenu::IsFullPage(MenuPage page) const
{
    return m_MenuType == MenuType_MainMenu && m_pEffects && (page == MenuPage_Help || page == MenuPage_Credits);
}

void ScreenElementMenu::ShowPage(MenuPage page)
{
    m_pActiveMenuPage = m_MenuPageMap[page];

    // Tornando indietro resta scelta la voce da cui si era partiti
    auto openedIt = std::find(m_OpenedPages.begin(), m_OpenedPages.end(), page);
    if (openedIt != m_OpenedPages.end())
    {
        m_OpenedPages.erase(openedIt + 1, m_OpenedPages.end());
    }
    else
    {
        m_OpenedPages.push_back(page);
        m_pActiveMenuPage->OnPageLoaded();
    }
}

void ScreenElementMenu::OpenDialogDelegate(IEventDataPtr pEventData)
{
    // Le finestre sono del menu principale, non della pausa
    if (m_MenuType == MenuType_MainMenu)
    {
        GameDialogs::Open(static_pointer_cast<EventData_Open_Dialog>(pEventData)->GetDialogName());
    }
}

// Mostra o nasconde una voce della pagina aperta
void ScreenElementMenu::ModifyMenuItemVisibilityDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Menu_Modifiy_Item_Visibility> pCastEventData =
        static_pointer_cast<EventData_Menu_Modifiy_Item_Visibility>(pEventData);

    std::string menuItemName = pCastEventData->GetMenuItemName();
    bool isVisible = pCastEventData->GetIsVisible();

    shared_ptr<ScreenElementMenuItem> pMenuItem = m_pActiveMenuPage->FindMenuItemByName(menuItemName);
    if (pMenuItem)
    {
        pMenuItem->VSetVisible(isVisible);
    }
    else
    {
        LOG_ERROR("Could not find menu item: " + menuItemName);
    }
}

// Accende o spegne una voce della pagina aperta
void ScreenElementMenu::ModifyMenuItemStateDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Menu_Modify_Item_State> pCastEventData =
        static_pointer_cast<EventData_Menu_Modify_Item_State>(pEventData);

    MenuItemState state = StringToMenuItemStateEnum(pCastEventData->GetMenuItemState());
    shared_ptr<ScreenElementMenuItem> pMenuItem =
        m_pActiveMenuPage->FindMenuItemByName(pCastEventData->GetMenuItemName());
    if (pMenuItem)
    {
        pMenuItem->SetState(state);
    }
    else
    {
        LOG_ERROR("Could not find menu item: " + pCastEventData->GetMenuItemName());
    }
}

void ScreenElementMenu::IngameMenuResumeGameDelegate(IEventDataPtr pEventData)
{
    VSetVisible(false);
}

void ScreenElementMenu::IngameMenuEndLifeDelegate(IEventDataPtr pEventData)
{
    VSetVisible(false);
}

void ScreenElementMenu::IngameMenuEndGameDelegate(IEventDataPtr pEventData)
{
    VSetVisible(false);
}

//-----------------------------------------------------------------------------
//
// ScreenElementMenuPage
//
//-----------------------------------------------------------------------------

ScreenElementMenuPage::ScreenElementMenuPage(SDL_Renderer* pRenderer)
    :
    m_pBackground(NULL),
    m_pRenderer(pRenderer)
{

}

ScreenElementMenuPage::~ScreenElementMenuPage()
{
    m_MenuItems.clear();
}

// Aggiorna tutte le voci
void ScreenElementMenuPage::VOnUpdate(uint32 msDiff)
{
    for (shared_ptr<ScreenElementMenuItem> pMenuItem : m_MenuItems)
    {
        pMenuItem->VOnUpdate(msDiff);
    }
}

// Disegna lo sfondo e poi le voci
void ScreenElementMenuPage::VOnRender(uint32 msDiff)
{
    if (m_pBackground)
    {
        assert(m_pBackground->GetTexture() != NULL);

        SDL_Rect backgroundRect = GetScreenRect();
        SDL_RenderCopy(m_pRenderer, m_pBackground->GetTexture(), &backgroundRect, NULL);
    }

    for (shared_ptr<ScreenElementMenuItem> pMenuItem : m_MenuItems)
    {
        if (pMenuItem->VIsVisible())
        {
            pMenuItem->VOnRender(msDiff);
        }
    }
}

bool ScreenElementMenuPage::VOnEvent(SDL_Event& evt)
{
    // Se una voce aspetta un tasto nuovo lo riceve lei, cosi' si possono assegnare
    // anche le frecce e le lettere che nel menu servono ad altro
    shared_ptr<ScreenElementMenuItem> pCapturingItem = GetActiveMenuItem();
    if (pCapturingItem && pCapturingItem->IsCapturingKey())
    {
        return pCapturingItem->VOnEvent(evt);
    }

    int activeMenuItemIdx = GetActiveMenuItemIdx();
    if (m_MenuItems.size() > 0)
    {
        assert(activeMenuItemIdx >= 0);
    }

    // Non puo' essere uno switch, perche' va controllata anche la ripetizione
    if (evt.type == SDL_KEYDOWN)
    {
        if (evt.key.repeat != 0)
        {
            return false;
        }

        SDL_Keycode keyCode = SDL_GetScancodeFromKey(evt.key.keysym.sym);
        if (keyCode == SDL_SCANCODE_DOWN)
        {
            MoveToMenuItemIdx(activeMenuItemIdx, 1);
            return true;
        }
        else if (keyCode == SDL_SCANCODE_UP)
        {
            MoveToMenuItemIdx(activeMenuItemIdx, -1);
            return true;
        }
        else if ((keyCode == SDL_SCANCODE_LEFT || keyCode == SDL_SCANCODE_RIGHT) && GetRowsInColumn() > 0)
        {
            // Negli elenchi a due colonne si passa da una all'altra
            const int target = activeMenuItemIdx + (keyCode == SDL_SCANCODE_LEFT ? -GetRowsInColumn() : GetRowsInColumn());
            if (activeMenuItemIdx <= 2 * GetRowsInColumn() && target >= 1 && target <= 2 * GetRowsInColumn() &&
                m_MenuItems[target]->CanBeFocused())
            {
                MoveToMenuItemIdx(target, 0);
            }
            return true;
        }
        else if (m_KeyToEventMap.find(keyCode) != m_KeyToEventMap.end())
        {
            // TODO: arrangiato
            if (keyCode == SDL_SCANCODE_ESCAPE ||
                keyCode == SDL_SCANCODE_SPACE || 
                keyCode == SDL_SCANCODE_RETURN)
            {
                SoundInfo soundInfo(SOUND_MENU_SELECT_MENU_ITEM);
                IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
                    new EventData_Request_Play_Sound(soundInfo)));
            }
            if (keyCode == SDL_SCANCODE_ESCAPE && m_PageType == MenuPage_Main)
            {
                // Suona due volte: per il tasto e per la voce Quit
                Util::PlaySimpleSound(SOUND_MENU_SELECT_MENU_ITEM);
            }
            IEventMgr::Get()->VQueueEvent(m_KeyToEventMap[keyCode]);
            return true;
        }
        else if (keyCode == SDL_SCANCODE_SPACE ||
                 keyCode == SDL_SCANCODE_RETURN ||
                 keyCode == SDL_SCANCODE_KP_ENTER)
        {
            if (shared_ptr<ScreenElementMenuItem> pActiveMenuItem = GetActiveMenuItem())
            {
                if (!pActiveMenuItem->Press())
                {
                    LOG_WARNING("No event is assigned to button: " + pActiveMenuItem->GetName());
                }
                return true;
            }
            else
            {
                LOG_WARNING("Could not find any active menu item !");
            }
        }
    }
    else if (evt.type == SDL_MOUSEBUTTONDOWN)
    {
        if (evt.button.button == SDL_BUTTON_LEFT)
        {
            SDL_Rect clickRect;
            clickRect.x = (int)(evt.button.x / g_MenuScale.x);
            clickRect.y = (int)(evt.button.y / g_MenuScale.y);
            clickRect.w = 1;
            clickRect.h = 1;

            for (shared_ptr<ScreenElementMenuItem> pMenuItem : m_MenuItems)
            {
                SDL_Rect itemRect = pMenuItem->GetMenuItemRect();
                if (SDL_HasIntersection(&clickRect, &itemRect))
                {
                    if (pMenuItem->CanBeFocused())
                    {
                        DeactivateAllMenuItems();
                        pMenuItem->Press();
                        return true;
                    }
                    if (pMenuItem->VIsVisible() && pMenuItem->IsChoice())
                    {
                        PlayDisabledSound();
                        return true;
                    }
                }
            }
        }
    }

    // La lettera di una voce la sceglie, e quella di prima si spegne
    if (evt.type == SDL_KEYDOWN)
    {
        for (shared_ptr<ScreenElementMenuItem> pMenuItem : m_MenuItems)
        {
            if (!pMenuItem->IsHotkey(evt))
            {
                continue;
            }
            if (!pMenuItem->CanBeFocused())
            {
                PlayDisabledSound();
                return true;
            }
            if (pMenuItem != GetActiveMenuItem())
            {
                Util::PlaySimpleSound(SOUND_MENU_CHANGE_MENU_ITEM);
                DeactivateAllMenuItems();
            }
            return pMenuItem->Press();
        }
    }

    for (shared_ptr<ScreenElementMenuItem> pMenuItem : m_MenuItems)
    {
        if (pMenuItem->VOnEvent(evt))
        {
            return true;
        }
    }

    return false;
}

bool ScreenElementMenuPage::Initialize(TiXmlElement* pElem)
{
    std::string pageName;
    ParseValueFromXmlElem(&pageName, pElem->FirstChildElement("PageName"));
    m_PageType = StringToMenuPageEnum(pageName);

    // Puo' essere nullptr
    m_pBackground = LoadImageFromXmlElement(pElem->FirstChildElement("BackgroundImage"));

    // Carica tutte le voci
    for (TiXmlElement* pMenuItemElem = pElem->FirstChildElement("MenuItem");
        pMenuItemElem != NULL;
        pMenuItemElem = pMenuItemElem->NextSiblingElement("MenuItem"))
    {
        shared_ptr<ScreenElementMenuItem> pItem(new ScreenElementMenuItem(m_pRenderer));
        if (!pItem->Initialize(pMenuItemElem))
        {
            LOG_ERROR("Could not initialize menu item");
            return false;
        }

        m_MenuItems.push_back(pItem);
    }

    // Carica i tasti
    for (TiXmlElement* pKeyboardEvent = pElem->FirstChildElement("KeyboardEvent");
        pKeyboardEvent != NULL;
        pKeyboardEvent = pKeyboardEvent->NextSiblingElement("KeyboardEvent"))
    {
        std::string keyStr;
        DO_AND_CHECK(ParseValueFromXmlElem(&keyStr, pKeyboardEvent->FirstChildElement("KeyType")));

        auto findIt = g_StringToSDLKeyCodeMap.find(keyStr);
        if (findIt == g_StringToSDLKeyCodeMap.end())
        {
            LOG_ERROR("Failed to find corresponding SDL key to : " + keyStr);
            return false;
        }

        IEventDataPtr pGeneratedEvent = 
            XmlElemToGeneratedEvent(pKeyboardEvent->FirstChildElement("GeneratedEvent"));
        if (pGeneratedEvent == nullptr)
        {
            LOG_ERROR("Failed to create generated event for menu keyboard key: " + keyStr);
            return false;
        }

        m_KeyToEventMap.insert(std::make_pair(findIt->second, pGeneratedEvent));
    }

    return true;
}

// Nessuna voce resta scelta
void ScreenElementMenuPage::DeactivateAllMenuItems()
{
    for (shared_ptr<ScreenElementMenuItem> pMenuItem : m_MenuItems)
    {
        if (pMenuItem->GetState() == MenuItemState_Active)
        {
            pMenuItem->SetState(MenuItemState_Inactive);
        }
    }
}

// Numero della voce scelta, -1 se non ce n'e'
int ScreenElementMenuPage::GetActiveMenuItemIdx()
{
    int idx = 0;
    for (shared_ptr<ScreenElementMenuItem> pMenuItem : m_MenuItems)
    {
        if (pMenuItem->GetState() == MenuItemState_Active)
        {
            return idx;
        }
        idx++;
    }

    return -1;
}

// La voce scelta, vuota se non ce n'e'
shared_ptr<ScreenElementMenuItem> ScreenElementMenuPage::GetActiveMenuItem()
{
    for (shared_ptr<ScreenElementMenuItem> pMenuItem : m_MenuItems)
    {
        if (pMenuItem->GetState() == MenuItemState_Active)
        {
            return pMenuItem;
        }
    }

    return nullptr;
}

bool ScreenElementMenuPage::MoveToMenuItemIdx(int oldIdx, int idxIncrement, bool playSound)
{
    // Alcune pagine non hanno niente da scegliere
    if (std::none_of(m_MenuItems.begin(), m_MenuItems.end(),
        [](const shared_ptr<ScreenElementMenuItem>& pItem) { return pItem->CanBeFocused(); }))
    {
        return false;
    }

    DeactivateAllMenuItems();

    // Verso l'alto
    int buttonIdx = oldIdx + idxIncrement;
    int tryCount = 0;

    while (true)
    {
        assert(tryCount <= (int)m_MenuItems.size() && "Could not find any button to switch focus to");

        // Dalla prima voce, andando su, si passa all'ultima
        if (buttonIdx < 0 && idxIncrement < 0)
        {
            buttonIdx = m_MenuItems.size() - 1;
        }
        // E' l'ultima voce
        if (buttonIdx >= (int)m_MenuItems.size() && idxIncrement > 0)
        {
            buttonIdx = 0;
        }

        if (m_MenuItems[buttonIdx]->Focus())
        {
            break;
        }

        buttonIdx += idxIncrement;
        tryCount++;
    }

    if (playSound)
    {
        // Fa partire il suono
        SoundInfo soundInfo(SOUND_MENU_CHANGE_MENU_ITEM);
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
            new EventData_Request_Play_Sound(soundInfo)));
    }

    return true;
}

std::string ScreenElementMenuPage::GetActiveItemName()
{
    shared_ptr<ScreenElementMenuItem> pItem = GetActiveMenuItem();
    return pItem ? pItem->GetName() : "";
}

void ScreenElementMenuPage::ActivateItem(const std::string& name)
{
    // Le voci della lingua hanno il numero in fondo: se quella di prima non si vede piu' si prende la sua sostituta
    const std::string family = name.substr(0, name.find_last_not_of("0123456789") + 1);
    for (const shared_ptr<ScreenElementMenuItem>& pItem : m_MenuItems)
    {
        if (pItem->VIsVisible() && !family.empty() && pItem->GetName().compare(0, family.size(), family) == 0)
        {
            DeactivateAllMenuItems();
            pItem->SetState(MenuItemState_Active);
            return;
        }
    }
}

void ScreenElementMenuPage::OnPageLoaded()
{
    for (shared_ptr<ScreenElementMenuItem> pMenuItem : m_MenuItems)
    {
        pMenuItem->StopCapturingKey();
        pMenuItem->UpdateState();
    }

    // Sceglie la prima voce attiva
    MoveToMenuItemIdx(m_MenuItems.size() - 1, 1, false);
}

// Nelle pagine dei livelli ci sono 7 voci per colonna. 0 = una colonna sola
int ScreenElementMenuPage::GetRowsInColumn() const
{
    switch (m_PageType)
    {
        case MenuPage_SinglePlayer_NewGame:
        case MenuPage_SinglePlayer_LoadGame:
            return 7;
        default:
            return 0;
    }
}

void ScreenElementMenuPage::PlayDisabledSound()
{
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
        new EventData_Request_Play_Sound(SoundInfo("/STATES/MENU/SOUNDS/DISABLE.WAV"))));
}

// Il riquadro di tutte le voci da scegliere e quello della voce scelta
bool ScreenElementMenuPage::GetChoiceRects(SDL_Rect& items, SDL_Rect& chosen)
{
    items.x = MENU_WIDTH;
    items.y = items.w = items.h = 0;
    chosen.x = chosen.y = chosen.w = chosen.h = 0;

    int right = 0;
    shared_ptr<ScreenElementMenuItem> pChosen = GetActiveMenuItem();
    shared_ptr<ScreenElementMenuItem> pLast;
    for (shared_ptr<ScreenElementMenuItem> pMenuItem : m_MenuItems)
    {
        if (!pMenuItem->VIsVisible() || !pMenuItem->IsChoice())
        {
            continue;
        }
        const SDL_Rect rect = pMenuItem->GetMenuItemRect();
        items.x = (std::min)(items.x, rect.x);
        right = max(right, rect.x + rect.w);
        pLast = pMenuItem;
        if (pMenuItem == pChosen)
        {
            chosen = rect;
        }
    }
    items.w = right - items.x;

    return (m_PageType == MenuPage_SinglePlayer_NewGame || m_PageType == MenuPage_SinglePlayer_LoadGame) && pChosen != pLast;
}

// Una voce della pagina, dato il nome
shared_ptr<ScreenElementMenuItem> ScreenElementMenuPage::FindMenuItemByName(std::string name)
{
    for (shared_ptr<ScreenElementMenuItem> pMenuItem : m_MenuItems)
    {
        if (pMenuItem->GetName() == name)
        {
            return pMenuItem;
        }
    }

    return nullptr;
}

//-----------------------------------------------------------------------------
//
// ScreenElementMenuItem
//
//-----------------------------------------------------------------------------

ScreenElementMenuItem::ScreenElementMenuItem(SDL_Renderer* pRenderer)
    :
    m_pRenderer(pRenderer),
    m_State(MenuItemState_None),
    m_Hotkey(SDL_SCANCODE_UNKNOWN),
    m_bVisible(true),
    m_bCenterHorizontally(false),
    m_Type(MenuItemType_None),
    m_KeyBindingAction(KeyBindingAction_None),
    m_KeyColumnX(0),
    m_PadColumnX(0),
    m_pPadTexture(NULL),
    m_ConditionLevel(-1),
    m_ConditionCheckpoint(-1),
    m_StartState(MenuItemState_None),
    m_ConditionState(MenuItemState_None),
    m_bCapturingKey(false),
    m_CaptureTimeMs(0),
    m_pTextTexture(NULL),
    m_pValueTexture(NULL),
    m_pTexturesFont(NULL)
{

}

ScreenElementMenuItem* ScreenElementMenuItem::s_pCapturingItem = NULL;

// Libera le scritte
ScreenElementMenuItem::~ScreenElementMenuItem()
{
    if (s_pCapturingItem == this)
    {
        s_pCapturingItem = NULL;
    }
    if (m_pPadTexture)
    {
        SDL_DestroyTexture(m_pPadTexture);
    }
    if (m_pTextTexture)
    {
        SDL_DestroyTexture(m_pTextTexture);
    }
    if (m_pValueTexture)
    {
        SDL_DestroyTexture(m_pValueTexture);
    }
}

// Posti dei cursori lungo la barra, dal piu' basso al piu' alto
static const int KNOB_PLACES[] = { 0, 18, 38, 58, 78, 98, 118, 138, 158, 178, 196 };

void ScreenElementMenuItem::VOnUpdate(uint32 msDiff)
{
    if (m_bCapturingKey)
    {
        m_CaptureTimeMs += msDiff;
    }

    // Un po' arrangiato, ma farlo con l'XML sarebbe molto piu' complicato
    if (m_Name == "SOUND_KNOB")
    {
        int soundVolume = g_pApp->GetAudio()->GetSoundVolume();
        m_Position.SetX(m_DefaultPosition.x + KNOB_PLACES[(std::min)(10, soundVolume / 10)]);
    }
    else if (m_Name == "MUSIC_KNOB")
    {
        int musicVolume = g_pApp->GetAudio()->GetMusicVolume();
        m_Position.SetX(m_DefaultPosition.x + KNOB_PLACES[(std::min)(10, musicVolume / 2)]);
    }
    else if (m_Name == "AREA_KNOB")
    {
        m_Position.SetX(m_DefaultPosition.x + KNOB_PLACES[g_pApp->GetGameConfig()->gameArea] + (g_pApp->GetGameConfig()->gameArea == 1 || g_pApp->GetGameConfig()->gameArea == 10 ? 2 : 0));
    }
}

// Il tasto da scrivere accanto al comando
std::string ScreenElementMenuItem::GetValueText() const
{
    if (m_Type != MenuItemType_KeyBinding)
    {
        return "";
    }

    if (m_bCapturingKey)
    {
        return g_pApp->GetGameDataLanguage() == "pl" ? "Nacisnij klawisz lub przycisk..." : Tr("Press a key or a pad button...");
    }

    return KeyBindings::GetKeyCaption(g_pApp->GetKeyBindings()->GetKey(m_KeyBindingAction));
}

int ScreenElementMenuItem::GetTextX() const
{
    // Le voci di testo stanno al centro
    if (m_Type == MenuItemType_TextButton)
    {
        return (int)((MENU_WIDTH - GetMenuTextSize(m_pTextTexture).x) / 2);
    }

    return (int)m_Position.x;
}

void ScreenElementMenuItem::RenderText(SDL_Texture* pTexture, int x, int y, SDL_Color color)
{
    if (pTexture == NULL)
    {
        return;
    }

    Point size = GetMenuTextSize(pTexture);
    SDL_Rect renderRect;
    renderRect.x = (int)(x * g_MenuScale.x);
    renderRect.y = (int)(y * g_MenuScale.y);
    renderRect.w = (int)(size.x * g_MenuScale.x);
    renderRect.h = (int)(size.y * g_MenuScale.y);

    // Ombra, per leggere bene sopra lo sfondo
    SDL_Rect shadowRect = renderRect;
    shadowRect.x += (int)g_MenuScale.x;
    shadowRect.y += (int)g_MenuScale.y;
    SDL_SetTextureColorMod(pTexture, 0, 0, 0);
    SDL_RenderCopy(m_pRenderer, pTexture, NULL, &shadowRect);

    SDL_SetTextureColorMod(pTexture, color.r, color.g, color.b);
    SDL_RenderCopy(m_pRenderer, pTexture, NULL, &renderRect);
}

void ScreenElementMenuItem::VOnRender(uint32 msDiff)
{
    if (IsTextItem())
    {
        // Le immagini si rifanno quando cambia il testo o l'ingrandimento
        TTF_Font* pFont = GetMenuTextFont();
        const bool hasFontChanged = pFont != m_pTexturesFont;
        if (m_pTextTexture == NULL || hasFontChanged)
        {
            if (m_pTextTexture)
            {
                SDL_DestroyTexture(m_pTextTexture);
            }
            m_pTextTexture = CreateMenuTextTexture(m_pRenderer, m_Text);
            m_ValueTextureText.clear();
        }

        std::string valueText = GetValueText();
        if (valueText != m_ValueTextureText || hasFontChanged)
        {
            if (m_pValueTexture)
            {
                SDL_DestroyTexture(m_pValueTexture);
            }
            m_pValueTexture = CreateMenuTextTexture(m_pRenderer, valueText);
            m_ValueTextureText = valueText;
        }

        const std::string padText = m_Type == MenuItemType_KeyBinding && m_PadColumnX > 0 ?
            g_pApp->GetKeyBindings()->GetPadCaption(m_KeyBindingAction) : "";
        if (padText != m_PadTextureText || hasFontChanged)
        {
            if (m_pPadTexture)
            {
                SDL_DestroyTexture(m_pPadTexture);
            }
            m_pPadTexture = CreateMenuTextTexture(m_pRenderer, padText);
            m_PadTextureText = padText;
        }
        m_pTexturesFont = pFont;

        SDL_Color color = m_State == MenuItemState_Active ? MENU_TEXT_COLOR_ACTIVE : MENU_TEXT_COLOR_INACTIVE;
        RenderText(m_pTextTexture, GetTextX(), (int)m_Position.y, color);

        if (m_Type == MenuItemType_KeyBinding)
        {
            // Lampeggia mentre aspetta un tasto
            bool isBlinkVisible = !m_bCapturingKey || (m_CaptureTimeMs / 400) % 2 == 0;
            if (isBlinkVisible)
            {
                RenderText(m_pValueTexture, m_KeyColumnX, (int)m_Position.y,
                    m_bCapturingKey ? MENU_TEXT_COLOR_CAPTURING : color);
            }
            if (!m_bCapturingKey)
            {
                RenderText(m_pPadTexture, m_PadColumnX, (int)m_Position.y, color);
            }
        }

        return;
    }

    shared_ptr<Image> pCurrImage = m_Images[m_State];
    if (pCurrImage == nullptr)
    {
        LOG_ERROR("Offending button: " + m_Name + " for state: " + ToStr(m_State));
        assert(false && "Image is in invalid state - no image for given state was found");
    }

    SDL_Rect renderRect;
    renderRect.x = (int)(GetImageX(pCurrImage) * g_MenuScale.x);
    renderRect.y = (int)(m_Position.y * g_MenuScale.y);
    renderRect.w = (int)(pCurrImage->GetWidth() * g_MenuScale.x);
    renderRect.h = (int)(pCurrImage->GetHeight() * g_MenuScale.y);

    SDL_RenderCopy(m_pRenderer, pCurrImage->GetTexture(), NULL, &renderRect);
}

bool ScreenElementMenuItem::OnCapturedKeyEvent(SDL_Event& evt)
{
    if (evt.type == SDL_MOUSEBUTTONDOWN)
    {
        m_bCapturingKey = false;
        return true;
    }

    // I tasti lasciati passano agli altri, altrimenti nel gioco resterebbero premuti
    if (evt.type != SDL_KEYDOWN)
    {
        return false;
    }

    if (evt.key.repeat != 0)
    {
        return true;
    }

    // Stessa conversione usata dai comandi del gioco
    SDL_Scancode key = SDL_GetScancodeFromKey(evt.key.keysym.sym);
    if (key == SDL_SCANCODE_ESCAPE)
    {
        // Annulla e tiene il tasto di prima
        m_bCapturingKey = false;
        return true;
    }

    if (!KeyBindings::IsKeyBindable(key))
    {
        // Aspetta un altro tasto
        return true;
    }

    m_bCapturingKey = false;
    g_pApp->GetKeyBindings()->SetKey(m_KeyBindingAction, key);
    g_pApp->SaveGameOptions();

    SoundInfo soundInfo(SOUND_MENU_SELECT_MENU_ITEM);
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
        new EventData_Request_Play_Sound(soundInfo)));

    return true;
}

bool ScreenElementMenuItem::VOnEvent(SDL_Event& evt)
{
    if (m_bCapturingKey)
    {
        return OnCapturedKeyEvent(evt);
    }

    if (evt.type == SDL_KEYDOWN && 
        SDL_GetScancodeFromKey(evt.key.keysym.sym) == m_Hotkey &&
        m_bVisible)
    {
        return Press();
    }

    // Una voce spenta non riceve eventi
    if (m_State != MenuItemState_Active)
    {
        return false;
    }

    if (evt.type == SDL_KEYDOWN)
    {
        auto findIt = m_KeyToEventMap.find(SDL_GetScancodeFromKey(evt.key.keysym.sym));
        if (findIt != m_KeyToEventMap.end())
        {
            for (IEventDataPtr pEvent : findIt->second)
            {
                IEventMgr::Get()->VQueueEvent(pEvent);
            }
        }
    }

    return false;
}

bool ScreenElementMenuItem::Initialize(TiXmlElement* pElem)
{
    SetPointIfDefined(&m_Position, pElem->FirstChildElement("Position"), "x", "y");
    SetPointIfDefined(&m_DefaultPosition, pElem->FirstChildElement("Position"), "x", "y");
    ParseValueFromXmlElem(&m_Name, pElem->FirstChildElement("Name"));

    std::string menuItemStateStr;
    if (!ParseValueFromXmlElem(&menuItemStateStr, pElem->FirstChildElement("State")))
    {
        LOG_ERROR("No default state for menu item: " + m_Name);
        return false;
    }
    m_State = StringToMenuItemStateEnum(menuItemStateStr);

    if (TiXmlElement* pStateConditionElem = pElem->FirstChildElement("StateCondition"))
    {
        std::string conditionForStateStr;
        ParseValueFromXmlElem(&conditionForStateStr, pStateConditionElem->FirstChildElement("ConditionForState"));
        ParseValueFromXmlElem(&m_Condition, pStateConditionElem->FirstChildElement("ConditionType"));
        ParseValueFromXmlElem(&m_ConditionLevel, pStateConditionElem->FirstChildElement("Level"));
        ParseValueFromXmlElem(&m_ConditionCheckpoint, pStateConditionElem->FirstChildElement("Checkpoint"));
        m_StartState = m_State;
        m_ConditionState = StringToMenuItemStateEnum(conditionForStateStr);
        if (IsConditionMet())
        {
            m_State = m_ConditionState;
        }
    }

    if (TiXmlElement* pVisibilityConditionElem = pElem->FirstChildElement("VisibilityCondition"))
    {
        std::string conditionTypeStr;
        ParseValueFromXmlElem(&conditionTypeStr, pVisibilityConditionElem->FirstChildElement("ConditionType"));
        
        // Si vede solo in certi casi,
        // quindi di partenza e' nascosta
        m_bVisible = false;

        if (conditionTypeStr == "SoundOn")
        {
            if (g_pApp->GetAudio()->IsSoundActive())
            {
                m_bVisible = true;
            }
        }
        else if (conditionTypeStr == "TouchControls")
        {
            // Senza schermo tattile la voce non serve
            m_bVisible = g_pApp->GetControlOptions()->touchScreen.enable && SDL_GetNumTouchDevices() > 0;
        }
        else if (conditionTypeStr == "SoundOff")
        {
            if (!g_pApp->GetAudio()->IsSoundActive())
            {
                m_bVisible = true;
            }
        }
        else if (conditionTypeStr == "MusicOn")
        {
            if (g_pApp->GetAudio()->IsMusicActive())
            {
                m_bVisible = true;
            }
        }
        else if (conditionTypeStr == "MusicOff")
        {
            if (!g_pApp->GetAudio()->IsMusicActive())
            {
                m_bVisible = true;
            }
        }
        else if (TiXmlElement* pOptionElem = pVisibilityConditionElem->FirstChildElement("Option"))
        {
            // Si vede quando la scelta ha il valore chiesto
            int value = 1;
            ParseValueFromXmlElem(&value, pVisibilityConditionElem->FirstChildElement("Value"));
            const int* pOption = pOptionElem->GetText() ? g_pApp->GetMenuOption(pOptionElem->GetText()) : NULL;
            m_bVisible = pOption != NULL && *pOption == value;
            // La lingua puo' essere quella del sistema: conta quella che si vede
            if (pOptionElem->GetText() && std::string(pOptionElem->GetText()) == "Language")
            {
                m_bVisible = Language::GetId() == value;
            }
        }
        else if (conditionTypeStr == "FullscreenOn")
        {
            if (g_pApp->IsFullscreen())
            {
                m_bVisible = true;
            }
        }
        else if (conditionTypeStr == "FullscreenOff")
        {
            if (!g_pApp->IsFullscreen())
            {
                m_bVisible = true;
            }
        }
    }
    std::string menuItemTypeStr;
    ParseValueFromXmlElem(&menuItemTypeStr, pElem->FirstChildElement("Type"));
    m_Type = StringToMenuItemType(menuItemTypeStr);

    ParseValueFromXmlElem(&m_bVisible, pElem->FirstChildElement("IsVisible"));

    if (m_Type == MenuItemType_KeyBinding)
    {
        std::string actionStr;
        ParseValueFromXmlElem(&actionStr, pElem->FirstChildElement("Action"));
        m_KeyBindingAction = KeyBindings::ConfigNameToAction(actionStr);
        if (m_KeyBindingAction == KeyBindingAction_None)
        {
            LOG_ERROR("Unknown key binding action: " + actionStr + " for menu item: " + m_Name);
            return false;
        }
        m_Text = KeyBindings::GetActionCaption(m_KeyBindingAction);

        if (!ParseValueFromXmlElem(&m_KeyColumnX, pElem->FirstChildElement("KeyColumnX")))
        {
            m_KeyColumnX = (int)m_Position.x + 200;
        }
        ParseValueFromXmlElem(&m_PadColumnX, pElem->FirstChildElement("PadColumnX"));
    }
    else if (m_Type == MenuItemType_TextButton)
    {
        // <Text> e' in inglese, <Text lang="pl"> per l'edizione polacca
        const std::string& textLanguage = g_pApp->GetGameDataLanguage();
        for (TiXmlElement* pTextElem = pElem->FirstChildElement("Text");
            pTextElem != NULL;
            pTextElem = pTextElem->NextSiblingElement("Text"))
        {
            const char* textLang = pTextElem->Attribute("lang");
            if (pTextElem->GetText() != NULL &&
                ((textLang == NULL && m_Text.empty()) || (textLang != NULL && textLanguage == textLang)))
            {
                m_Text = Tr(pTextElem->GetText());
            }
        }
    }

    if (shared_ptr<Image> pImage = LoadImageFromXmlElement(pElem->FirstChildElement("DisabledImage")))
    {
        m_Images.insert(std::make_pair(MenuItemState_Disabled, pImage));
    }
    if (shared_ptr<Image> pImage = LoadImageFromXmlElement(pElem->FirstChildElement("InactiveImage")))
    {
        m_Images.insert(std::make_pair(MenuItemState_Inactive, pImage));
    }
    if (shared_ptr<Image> pImage = LoadImageFromXmlElement(pElem->FirstChildElement("ActiveImage")))
    {
        m_Images.insert(std::make_pair(MenuItemState_Active, pImage));
    }

    // Le posizioni nell'XML valgono per le immagini inglesi. Nelle edizioni tradotte le scritte
    // sono larghe in modo diverso: quelle in mezzo si centrano secondo la loro larghezza,
    // quelle in colonna e i cursori restano dove dice l'XML.
    if ((m_Type == MenuItemType_Button || m_Type == MenuItemType_Text) && m_Images.count(m_State) != 0)
    {
        const double menuCenterX = MENU_WIDTH / 2.0;
        // Per le scritte tradotte vale la larghezza di quella che hanno sostituito
        TiXmlElement* pCaptionElem = pElem->FirstChildElement("InactiveImage");
        const int originalWidth = pCaptionElem && pCaptionElem->GetText() ? Language::GetOriginalWidth(pCaptionElem->GetText()) : -1;
        const double xmlCenterX = m_Position.x + (originalWidth >= 0 ? originalWidth : m_Images[m_State]->GetWidth()) / 2.0;
        m_bCenterHorizontally = fabs(xmlCenterX - menuCenterX) <= MENU_CENTERING_TOLERANCE;
        if (originalWidth >= 0)
        {
            // I titoli con gli accenti cominciano un po' piu' in alto
            m_Position.y += m_Images[m_State]->GetOffsetY();
        }
    }

    /*for (TiXmlElement* pMenuItemImageElem = pElem->FirstChildElement("MenuItemImage");
        pMenuItemImageElem != NULL;
        pMenuItemImageElem = pMenuItemImageElem->NextSiblingElement("MenuItemImage"))
    {
        shared_ptr<MenuItemImage> pMenuItemImage(new MenuItemImage);
        pMenuItemImage->pImage = LoadImageFromXmlElement(pMenuItemImageElem->FirstChildElement("Image"));
        ParseValueFromXmlElem(&pMenuItemImage->imageTag, pMenuItemImageElem->FirstChildElement("ImageTag"));

        std::string stateStr;
        pMenuItemImage->currentState = StringToMenuItemStateEnum(stateStr);

        if (pMenuItemImage->pImage == nullptr)
        {
            LOG_ERROR("Failed to load image with tag: " + pMenuItemImage->imageTag);
            return false;
        }

        m_MenuItemImageList.push_back(pMenuItemImage);
    }*/

    // <Hotkey> e' la lettera sottolineata della scritta inglese, <Hotkey lang="pl"> quella
    // dell'edizione tradotta. Se per la traduzione non c'e', la voce resta senza tasto,
    // perche' la lettera inglese non sarebbe sottolineata.
    const std::string& language = g_pApp->GetGameDataLanguage();
    for (TiXmlElement* pHotkeyElem = pElem->FirstChildElement("Hotkey");
        pHotkeyElem != NULL;
        pHotkeyElem = pHotkeyElem->NextSiblingElement("Hotkey"))
    {
        const char* hotkeyLang = pHotkeyElem->Attribute("lang");
        if ((hotkeyLang == NULL && language == "en") || (hotkeyLang != NULL && language == hotkeyLang))
        {
            std::string hotkeyStr;
            if (ParseValueFromXmlElem(&hotkeyStr, pHotkeyElem))
            {
                m_Hotkey = StringToSDLKeycode(hotkeyStr);
            }
        }
    }
    // Nelle scritte tradotte la lettera sottolineata e' un'altra
    TiXmlElement* pImageElem = pElem->FirstChildElement("InactiveImage");
    if (const char hotkey = pImageElem && pImageElem->GetText() ? Language::GetCaptionHotkey(pImageElem->GetText()) : 0)
    {
        m_Hotkey = StringToSDLKeycode(std::string(1, hotkey));
    }

    for (TiXmlElement* pGeneratedEventElem = pElem->FirstChildElement("GeneratedEvent");
         pGeneratedEventElem != NULL;
         pGeneratedEventElem = pGeneratedEventElem->NextSiblingElement("GeneratedEvent"))
    {
        IEventDataPtr pEvent = XmlElemToGeneratedEvent(pGeneratedEventElem);
        if (pEvent == nullptr)
        {
            LOG_ERROR("Failed to create generated event for menu item: " + m_Name);
            return false;
        }
        m_GeneratedEventList.push_back(pEvent);
    }

    if (TiXmlElement* pStateEnterEventsElem = pElem->FirstChildElement("StateEnterEvents"))
    {
        for (TiXmlElement* pEventElem = pStateEnterEventsElem->FirstChildElement("Event");
            pEventElem != NULL;
            pEventElem = pEventElem->NextSiblingElement("Event"))
        {
            std::string forStateStr;
            if (!ParseValueFromXmlElem(&forStateStr, pEventElem->FirstChildElement("ForState")))
            {
                LOG_ERROR("StateEnterEvent is missing state element !");
                return false;
            }
            MenuItemState forState = StringToMenuItemStateEnum(forStateStr);

            IEventDataPtr pEvent = XmlElemToGeneratedEvent(pEventElem);
            if (pEvent == nullptr)
            {
                LOG_ERROR("Failed to create generated event for menu item: " + m_Name);
                return false;
            }
            
            m_StateEnterEventMap[forState].push_back(pEvent);
        }
    }

    if (TiXmlElement* pStateEnterEventsElem = pElem->FirstChildElement("StateLeaveEvents"))
    {
        for (TiXmlElement* pEventElem = pStateEnterEventsElem->FirstChildElement("Event");
            pEventElem != NULL;
            pEventElem = pEventElem->NextSiblingElement("Event"))
        {
            std::string forStateStr;
            if (!ParseValueFromXmlElem(&forStateStr, pEventElem->FirstChildElement("ForState")))
            {
                LOG_ERROR("StateEnterEvent is missing state element !");
                return false;
            }
            MenuItemState forState = StringToMenuItemStateEnum(forStateStr);

            IEventDataPtr pEvent = XmlElemToGeneratedEvent(pEventElem);
            if (pEvent == nullptr)
            {
                LOG_ERROR("Failed to create generated event for menu item: " + m_Name);
                return false;
            }

            m_StateLeaveEventMap[forState].push_back(pEvent);
        }
    }

    if (TiXmlElement* pKeyAllKeyEventsElem = pElem->FirstChildElement("KeyEvents"))
    {
        for (TiXmlElement* pKeyEventElem = pKeyAllKeyEventsElem->FirstChildElement("KeyEvent");
            pKeyEventElem != NULL;
            pKeyEventElem = pKeyEventElem->NextSiblingElement("KeyEvent"))
        {
            std::string keyStr;
            if (!ParseValueFromXmlElem(&keyStr, pKeyEventElem->FirstChildElement("Key")))
            {
                LOG_ERROR("KeyEvent has no Key defined !");
                return false;
            }
            SDL_Scancode keyCode = StringToSDLKeycode(keyStr);

            for (TiXmlElement* pEventElem = pKeyEventElem->FirstChildElement("Event");
                pEventElem != NULL;
                pEventElem = pEventElem->NextSiblingElement("Event"))
            {
                IEventDataPtr pEvent = XmlElemToGeneratedEvent(pEventElem);
                if (pEvent == nullptr)
                {
                    LOG_ERROR("Failed to create KeyEvent for menu item: " + m_Name);
                    return false;
                }

                m_KeyToEventMap[keyCode].push_back(pEvent);
            }
        }
    }

    if (m_Images.empty() && !IsTextItem())
    {
        LOG_ERROR("No images for menu item: " + m_Name);
        return false;
    }

    return true;
}

// Vero se vale la condizione scritta nell'XML, per esempio i suoni spenti
// o una bandiera gia' raggiunta
bool ScreenElementMenuItem::IsConditionMet() const
{
    if (m_Condition == "SoundOff")
    {
        return !g_pApp->GetAudio()->IsSoundActive();
    }
    if (m_Condition == "NoMovies")
    {
        return !Cutscenes::AreAvailable();
    }
    if (m_Condition == "CheckpointReached")
    {
        return g_pApp->GetGameLogic()->GetGameSaveMgr()->HasCheckpointSave(m_ConditionLevel, m_ConditionCheckpoint);
    }
    if (m_Condition == "LevelFinished")
    {
        return g_pApp->GetGameLogic()->GetGameSaveMgr()->IsLevelFinished(m_ConditionLevel);
    }
    return false;
}

void ScreenElementMenuItem::UpdateState()
{
    // La voce del suono la cambiano gia' i suoi pulsanti
    if (m_Condition.empty() || m_Condition == "SoundOff")
    {
        return;
    }

    const MenuItemState state = IsConditionMet() ? m_ConditionState : m_StartState;
    if ((state == MenuItemState_Disabled) != (m_State == MenuItemState_Disabled))
    {
        SetState(state);
    }
}

bool ScreenElementMenuItem::CapturePadButton(int button)
{
    if (s_pCapturingItem == NULL || !s_pCapturingItem->m_bCapturingKey)
    {
        return false;
    }

    if (button == SDL_CONTROLLER_BUTTON_BACK || button == SDL_CONTROLLER_BUTTON_START)
    {
        // Lascia tutto com'era
        s_pCapturingItem->m_bCapturingKey = false;
        return true;
    }
    if (!KeyBindings::IsPadBindable(s_pCapturingItem->m_KeyBindingAction, button))
    {
        return true;
    }

    s_pCapturingItem->m_bCapturingKey = false;
    g_pApp->GetKeyBindings()->SetPadButton(s_pCapturingItem->m_KeyBindingAction, button);
    g_pApp->SaveGameOptions();
    Util::PlaySimpleSound(SOUND_MENU_SELECT_MENU_ITEM);
    return true;
}

bool ScreenElementMenuItem::Press()
{
    if (CanBeFocused() && m_Type == MenuItemType_KeyBinding)
    {
        Focus();
        m_bCapturingKey = true;
        s_pCapturingItem = this;
        m_CaptureTimeMs = 0;

        SoundInfo soundInfo(SOUND_MENU_SELECT_MENU_ITEM);
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
            new EventData_Request_Play_Sound(soundInfo)));

        return true;
    }

    if (CanBeFocused())
    {
        if (m_GeneratedEventList.empty())
        {
            LOG_WARNING("No press events for item: " + m_Name);
        }

        Focus();

        for (IEventDataPtr pEvent : m_GeneratedEventList)
        {
            IEventMgr::Get()->VQueueEvent(pEvent);
        }

        // In coda dopo i comandi: chi spegne i suoni non si sente, chi li accende si'
        SoundInfo soundInfo(SOUND_MENU_SELECT_MENU_ITEM);
        IEventMgr::Get()->VQueueEvent(IEventDataPtr(
            new EventData_Request_Play_Sound(soundInfo)));

        return true;
    }

    return false;
}

// Cambia stato, se la voce ha un'immagine per quello nuovo
bool ScreenElementMenuItem::SetState(MenuItemState state)
{
    if (m_Images.find(state) != m_Images.end() || IsTextItem())
    {
        if (state != m_State)
        {
            OnStateChanged(state, m_State);
        }

        m_State = state;
        return true;
    }

    return false;
}

bool ScreenElementMenuItem::CanBeFocused()
{
    if (!m_bVisible)
    {
        return false;
    }

    if (IsTextItem())
    {
        return m_State != MenuItemState_Disabled;
    }

    // Per ora si possono scegliere solo i pulsanti
    if (m_Type != MenuItemType_Button)
    {
        return false;
    }

    return (m_Images.find(MenuItemState_Active) != m_Images.end() &&
            m_State != MenuItemState_Disabled);
}

// Sceglie la voce, falso se non si puo'
bool ScreenElementMenuItem::Focus()
{
    if (!CanBeFocused())
    {
        return false;
    }

    SetState(MenuItemState_Active);
    return true;
}

// Manda gli eventi legati allo stato lasciato e a quello nuovo
void ScreenElementMenuItem::OnStateChanged(MenuItemState newState, MenuItemState oldState)
{
    auto stateEnterFindIt = m_StateEnterEventMap.find(newState);
    if (stateEnterFindIt != m_StateEnterEventMap.end())
    {
        for (IEventDataPtr pEvent : stateEnterFindIt->second)
        {
            IEventMgr::Get()->VQueueEvent(pEvent);
        }
    }

    auto stateLeaveFindIt = m_StateLeaveEventMap.find(oldState);
    if (stateLeaveFindIt != m_StateLeaveEventMap.end())
    {
        for (IEventDataPtr pEvent : stateLeaveFindIt->second)
        {
            IEventMgr::Get()->VQueueEvent(pEvent);
        }
    }
}

// Da dove comincia l'immagine, al centro o nel posto dato
int ScreenElementMenuItem::GetImageX(const shared_ptr<Image>& pImage) const
{
    if (m_bCenterHorizontally)
    {
        return (MENU_WIDTH - pImage->GetWidth()) / 2;
    }

    return (int)m_Position.x + pImage->GetOffsetX();
}

SDL_Rect ScreenElementMenuItem::GetMenuItemRect()
{
    if (IsTextItem())
    {
        Point textSize = GetMenuTextSize(m_pTextTexture);
        SDL_Rect itemRect;
        itemRect.x = GetTextX();
        itemRect.y = (int)m_Position.y;
        itemRect.w = (int)textSize.x;
        itemRect.h = (int)textSize.y;

        // Si puo' cliccare su tutta la riga, tasto compreso
        if (m_Type == MenuItemType_KeyBinding)
        {
            itemRect.w = max(itemRect.w, m_KeyColumnX + (int)GetMenuTextSize(m_pValueTexture).x - itemRect.x);
            if (m_PadColumnX > 0)
            {
                itemRect.w = max(itemRect.w, m_PadColumnX + (int)GetMenuTextSize(m_pPadTexture).x - itemRect.x);
            }
        }

        return itemRect;
    }

    int itemWidth, itemHeight;
    SDL_QueryTexture(m_Images[m_State]->GetTexture(), NULL, NULL, &itemWidth, &itemHeight);

    SDL_Rect itemRect;
    itemRect.x = GetImageX(m_Images[m_State]);
    itemRect.y = (int)m_Position.y;
    itemRect.w = itemWidth;
    itemRect.h = itemHeight;

    return itemRect;
}