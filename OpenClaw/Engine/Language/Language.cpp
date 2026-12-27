#include "Language.h"

#include "Captions.h"
#include "../GameApp/BaseGameApp.h"
#include "../Resource/Loaders/XmlLoader.h"

#ifdef VITA
#include <psp2/apputil.h>
#include <psp2/system_param.h>
#elif defined(_WIN32)
#include <windows.h>
#endif

static const char* const LANGUAGES_FILE = "LANGUAGES.XML";
static const char* const HELP_IMAGE = "/STATES/HELP/SCREENS/HELP.PCX";
static const char* const HELP_BACKGROUND = "/STATES/MENU/SCREENS/MENU.PCX";
static const std::string LANGUAGE_CODES[Language_Count] = { "", "en", "it", "fr", "es" };

// Una scritta del gioco che ha una traduzione
struct CaptionEntry
{
    TiXmlElement* pElem;
    std::string style;
    std::string keepImage;
    int width;
};

static TiXmlElement* s_pRoot = NULL;
static bool s_bCanTranslate = false;
static int s_Language = Language_English;
static std::map<std::string, std::string> s_Texts;
static std::map<std::string, CaptionEntry> s_Captions;
static std::map<std::string, shared_ptr<Image>> s_Images;

static std::string ToUpper(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), (int(*)(int))std::toupper);
    return text;
}

static std::string GetAttribute(TiXmlElement* pElem, const char* pName)
{
    const char* pValue = pElem->Attribute(pName);
    return pValue ? pValue : "";
}

// La lingua del sistema, o inglese se il gioco non la conosce
static int GetSystemLanguage()
{
    std::string code;
#ifdef VITA
    // La console risponde solo se prima si avvia la libreria. Se era gia' avviata non fa niente
    SceAppUtilInitParam init = {};
    SceAppUtilBootParam boot = {};
    sceAppUtilInit(&init, &boot);
    int language = SCE_SYSTEM_PARAM_LANG_ENGLISH_US;
    const int result = sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG, &language);
    LOG("Console language: " + ToStr(language) + (result < 0 ? ", not available" : ""));
    code = language == SCE_SYSTEM_PARAM_LANG_ITALIAN ? "it" : language == SCE_SYSTEM_PARAM_LANG_FRENCH ? "fr" :
        language == SCE_SYSTEM_PARAM_LANG_SPANISH ? "es" : "en";
#elif defined(_WIN32)
    const int language = PRIMARYLANGID(GetUserDefaultUILanguage());
    code = language == LANG_ITALIAN ? "it" : language == LANG_FRENCH ? "fr" : language == LANG_SPANISH ? "es" : "en";
#else
    for (const char* pName : { "LC_ALL", "LC_MESSAGES", "LANG" })
    {
        const char* pValue = getenv(pName);
        if (pValue != NULL && *pValue != 0)
        {
            code = std::string(pValue).substr(0, 2);
            break;
        }
    }
#endif
    for (int i = Language_English; i < Language_Count; i++)
    {
        if (LANGUAGE_CODES[i] == code)
        {
            return i;
        }
    }
    return Language_English;
}

void Language::Load(bool bCanTranslate)
{
    s_bCanTranslate = false;
    s_Captions.clear();

    TiXmlElement* pFile = bCanTranslate ? XmlResourceLoader::LoadAndReturnRootXmlElement(LANGUAGES_FILE) : NULL;
    if (pFile == NULL)
    {
        return;
    }
    // Una copia: quello letto puo' essere tolto dalla memoria per fare posto
    delete s_pRoot;
    s_pRoot = static_cast<TiXmlElement*>(pFile->Clone());
    for (TiXmlElement* pCaption = s_pRoot->FirstChildElement("Caption"); pCaption != NULL;
        pCaption = pCaption->NextSiblingElement("Caption"))
    {
        for (TiXmlElement* pImage = pCaption->FirstChildElement("Image"); pImage != NULL;
            pImage = pImage->NextSiblingElement("Image"))
        {
            if (pImage->GetText())
            {
                s_Captions[ToUpper(pImage->GetText())] = CaptionEntry { pCaption, GetAttribute(pImage, "style"), GetAttribute(pImage, "keep"), atoi(GetAttribute(pImage, "width").c_str()) };
            }
        }
    }
    s_bCanTranslate = true;
}

// Cambia lingua. Se non e' scelta usa quella del sistema
void Language::Set(int languageId)
{
    if (languageId <= Language_System || languageId >= Language_Count)
    {
        languageId = GetSystemLanguage();
    }
    s_Language = languageId;
    s_Texts.clear();
    s_Images.clear();
    if (!s_bCanTranslate || IsEnglish())
    {
        return;
    }
    const char* pCode = LANGUAGE_CODES[s_Language].c_str();
    for (TiXmlElement* pText = s_pRoot->FirstChildElement("Text"); pText != NULL;
        pText = pText->NextSiblingElement("Text"))
    {
        s_Texts[GetAttribute(pText, "en")] = GetAttribute(pText, pCode);
    }
}

const std::string& Language::GetCode()
{
    return LANGUAGE_CODES[s_Language];
}

bool Language::IsEnglish()
{
    return s_Language == Language_English;
}

const std::string& Language::Translate(const std::string& text)
{
    auto findIt = s_Texts.find(text);
    return findIt != s_Texts.end() ? findIt->second : text;
}

static const CaptionEntry* FindCaption(const std::string& imagePath, std::string& outText)
{
    auto findIt = s_Captions.find(ToUpper(imagePath));
    if (!s_bCanTranslate || findIt == s_Captions.end())
    {
        return NULL;
    }
    // In inglese ci sono le immagini originali, tranne che per le voci nuove
    outText = GetAttribute(findIt->second.pElem, LANGUAGE_CODES[s_Language].c_str());
    return outText.empty() ? NULL : &findIt->second;
}

// La pagina di aiuto con i comandi
static shared_ptr<Image> GetHelpScreen()
{
    TiXmlElement* pHelp = s_bCanTranslate && !Language::IsEnglish() ? s_pRoot->FirstChildElement("Help") : NULL;
    if (pHelp == NULL)
    {
        return nullptr;
    }
    shared_ptr<Image>& pImage = s_Images["HELP"];
    if (!pImage)
    {
        const char* pCode = LANGUAGE_CODES[s_Language].c_str();
        std::vector<std::pair<std::string, std::string>> rows;
        for (TiXmlElement* pRow = pHelp->FirstChildElement("Row"); pRow != NULL; pRow = pRow->NextSiblingElement("Row"))
        {
            const std::string row = GetAttribute(pRow, pCode);
            const size_t middle = row.find('|');
            rows.push_back(std::make_pair(row.substr(0, middle), middle == std::string::npos ? "" : row.substr(middle + 1)));
        }
        pImage = Captions::CreateHelp(HELP_BACKGROUND, GetAttribute(pHelp, pCode), rows);
    }
    return pImage;
}

shared_ptr<Image> Language::GetCaption(const std::string& imagePath)
{
    if (ToUpper(imagePath) == HELP_IMAGE)
    {
        return GetHelpScreen();
    }
    CaptionRequest request;
    const CaptionEntry* pEntry = FindCaption(imagePath, request.text);
    if (pEntry == NULL)
    {
        return nullptr;
    }
    const std::string path = ToUpper(imagePath);
    auto findIt = s_Images.find(path);
    if (findIt != s_Images.end())
    {
        return findIt->second;
    }

    const std::string font = GetAttribute(pEntry->pElem, "font");
    request.font = font == "Big" ? CaptionFont_Big : font == "Small" ? CaptionFont_Small : CaptionFont_Normal;
    request.style = pEntry->style == "Active" ? CaptionStyle_Active :
        pEntry->style == "Disabled" ? CaptionStyle_Disabled : CaptionStyle_Normal;

    // Le voci che si danno il cambio (acceso e spento) sono larghe uguali
    const std::string group = GetAttribute(pEntry->pElem, "group");
    for (TiXmlElement* pOther = s_pRoot->FirstChildElement("Caption"); !group.empty() && pOther != NULL;
        pOther = pOther->NextSiblingElement("Caption"))
    {
        if (GetAttribute(pOther, "group") == group)
        {
            request.groupTexts.push_back(GetAttribute(pOther, LANGUAGE_CODES[s_Language].c_str()));
        }
    }

    if (pEntry->pElem->Attribute("keepX", &request.keepX))
    {
        request.bCanGrow = GetAttribute(pEntry->pElem, "grow") == "1";
        static const std::string FOLDER = "/STATES/MENU/IMAGES/MAIN/";
        request.keepImage = !pEntry->keepImage.empty() ? pEntry->keepImage :
            path.substr(FOLDER.size(), path.size() - FOLDER.size() - 4);
    }
    return s_Images[path] = Captions::Create(request);
}

char Language::GetCaptionHotkey(const std::string& imagePath)
{
    std::string text;
    if (FindCaption(imagePath, text) == NULL)
    {
        return 0;
    }
    const size_t mark = text.find('_');
    if (mark == std::string::npos || mark + 1 >= text.size())
    {
        return 0;
    }
    // La "É" sottolineata si preme con la E
    return (uint8)text[mark + 1] < 0x80 ? text[mark + 1] : (text.compare(mark + 1, 2, "É") == 0 ? 'E' : 0);
}

int Language::GetOriginalWidth(const std::string& imagePath)
{
    std::string text;
    const CaptionEntry* pEntry = FindCaption(imagePath, text);
    return pEntry ? pEntry->width : -1;
}

bool Language::CanTranslate()
{
    return s_bCanTranslate;
}

int Language::GetId()
{
    return s_Language;
}
