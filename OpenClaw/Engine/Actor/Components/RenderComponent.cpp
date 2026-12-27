#include "RenderComponent.h"
#include "../../GameApp/BaseGameApp.h"
#include "../../GameApp/BaseGameLogic.h"
#include "../../Graphics2D/Image.h"

#include "../../Resource/Loaders/PidLoader.h"

#include "PositionComponent.h"
#include "../ActorTemplates.h"

#include "../../Scene/ActorSceneNode.h"
#include "../../UserInterface/HumanView.h"
#include "../../Scene/TilePlaneSceneNode.h"
#include "../../Scene/HUDSceneNode.h"

#include "../../Events/Events.h"
#include "../Actor.h"

#include <algorithm>
#include <cctype>
#include <cstring>

const char* ActorRenderComponent::g_Name = "ActorRenderComponent";
const char* TilePlaneRenderComponent::g_Name = "TilePlaneRenderComponent";
const char* HUDRenderComponent::g_Name = "HUDRenderComponent";

//=================================================================================================
// BaseRenderComponent
//
//=================================================================================================

// Un'immagine di un personaggio: quale file, con che nome la cerca l'animazione
struct ImageToLoad
{
    std::string path;
    std::string fileName;   // Nome del file senza cartella
    std::string key;        // Nome usato dal personaggio, di solito frameXXX
    int devHead;            // Gruppo del tesoro, -1 se non serve
    std::weak_ptr<ResourceHandle> handle;   // Dove sta in memoria dopo la prima volta
};

// Le immagini che corrispondono a un percorso come /GAME/IMAGES/TREASURE/COINS/*.PID.
// I file dell'archivio non cambiano: l'elenco si prepara la prima volta e poi si riusa. Rifarlo per ogni
// moneta che usciva da un nemico era una delle cause degli scatti sulla Vita
static std::vector<ImageToLoad>& GetImagesToLoad(const std::string& imagesPath, bool bAlwaysRename)
{
    static std::map<std::pair<std::string, bool>, std::vector<ImageToLoad>> s_KnownPaths;
    const auto pathKey = std::make_pair(imagesPath, bAlwaysRename);
    auto known = s_KnownPaths.find(pathKey);
    if (known != s_KnownPaths.end())
    {
        return known->second;
    }

    // Solo i file di questa cartella, non quelli delle cartelle dentro
    const std::string imageDir = imagesPath.substr(0, imagesPath.find_last_of("/"));
    const std::vector<std::string> allPathNames = g_pApp->GetResourceCache()->GetAllFilesInDirectory(imageDir.c_str());

    std::string pattern(imagesPath);
    std::transform(pattern.begin(), pattern.end(), pattern.begin(), (int(*)(int)) std::tolower);
    std::vector<std::string> matchingPathNames;
    for (const std::string& imagePath : allPathNames)
    {
        if (WildcardMatch(pattern.c_str(), imagePath.c_str()))
        {
            matchingPathNames.push_back(imagePath);
        }
    }

    // Alcune decorazioni hanno una sola immagine senza numero (es. GONG/GONG.PID)
    if (matchingPathNames.empty() &&
        pattern.size() > 6 && pattern.compare(pattern.size() - 6, 6, "*1.pid") == 0)
    {
        for (const std::string& imagePath : allPathNames)
        {
            if (WildcardMatch("*.pid", imagePath.c_str()))
            {
                matchingPathNames.push_back(imagePath);
                break;
            }
        }
    }

    std::vector<ImageToLoad> images;
    for (const std::string& imagePath : matchingPathNames)
    {
        // Carica solo i tipi di immagine conosciuti
        if (!WildcardMatch("*.pid", imagePath.c_str()))
        {
            continue;
        }

        ImageToLoad toLoad;
        toLoad.path = imagePath;
        toLoad.fileName = StripPathAndExtension(imagePath);
        toLoad.key = toLoad.fileName;
        toLoad.devHead = -1;

        std::string upperPath = imagePath;
        std::transform(upperPath.begin(), upperPath.end(), upperPath.begin(), (int(*)(int))std::toupper);
        if (upperPath.find("GAME/IMAGES/TREASURE/") != std::string::npos)
        {
            if (upperPath.find("/GECKOS/") != std::string::npos || upperPath.find("/SCEPTERS/") != std::string::npos) { toLoad.devHead = 0; }
            else if (upperPath.find("/CROSSES/") != std::string::npos) { toLoad.devHead = 1; }
            else if (upperPath.find("/CHALICES/") != std::string::npos) { toLoad.devHead = 2; }
        }

        // Il nome diventa sempre frameXXX, qualunque sia quello del file
        if (toLoad.fileName.length() > 3 /* Trucco per la bandiera del salvataggio */ || bAlwaysRename)
        {
            std::string number = toLoad.fileName;
            number.erase(std::remove_if(number.begin(), number.end(), (int(*)(int))std::isalpha), number.end());
            if (!number.empty())
            {
                toLoad.key = "frame" + Util::ConvertToThreeDigitsString(std::stoi(number));
            }
        }
        images.push_back(toLoad);
    }

    return s_KnownPaths.insert(std::make_pair(pathKey, images)).first->second;
}

// Un granchio ha una quarantina di immagini gia' pronte: cercarle ogni volta per nome era meta' della sua nascita
static shared_ptr<Image> GetKnownImage(ImageToLoad& toLoad, WapPal* pPalette)
{
    if (shared_ptr<ResourceHandle> pHandle = g_pApp->GetResourceCache()->Reuse(toLoad.handle))
    {
        shared_ptr<PidResourceExtraData> pData = std::static_pointer_cast<PidResourceExtraData>(pHandle->GetExtraData());
        if (pData && pData->GetImage())
        {
            return pData->GetImage();
        }
    }

    shared_ptr<Image> pImage = PidResourceLoader::LoadAndReturnImage(toLoad.path.c_str(), pPalette);
    Resource resource(toLoad.path);
    toLoad.handle = g_pApp->GetResourceCache()->GetHandle(&resource);
    return pImage;
}

bool BaseRenderComponent::VInit(TiXmlElement* pXmlData)
{
    assert(pXmlData != NULL);

    WapPal* palette = g_pApp->GetCurrentPalette();

    for (TiXmlElement* pImagePathElem = pXmlData->FirstChildElement("ImagePath");
        pImagePathElem; pImagePathElem = pImagePathElem->NextSiblingElement("ImagePath"))
    {
        if (palette == NULL)
        {
            LOG_ERROR("Attempting to create BaseRenderComponent without existing palette");
            return false;
        }

        const char* imagesPath = pImagePathElem->GetText();
        assert(imagesPath != NULL);

        const char* actorType = pXmlData->Parent()->ToElement()->Attribute("Type");
        const bool bAlwaysRename = actorType != NULL && strcmp(actorType, "GAME_CHECKPOINTFLAG") == 0;

        for (ImageToLoad& toLoad : GetImagesToLoad(imagesPath, bAlwaysRename))
        {
            shared_ptr<Image> image = GetKnownImage(toLoad, palette);
            if (!image)
            {
                LOG_WARNING("Failed to load image: " + toLoad.path);
                return false;
            }

            if (toLoad.devHead >= 0)
            {
                image->SetDevHead(toLoad.devHead);
            }

            // Controlla che non sia gia' caricata
            if (m_ImageMap.count(toLoad.fileName) > 0)
            {
                LOG_WARNING("Trying to load existing image: " + toLoad.path);
                continue;
            }

            m_ImageMap.insert(std::make_pair(toLoad.key, image));
        }
    }

    if (m_ImageMap.empty())
    {
        LOG_WARNING("Image map for render component is empty. Actor type: " + std::string(pXmlData->Parent()->ToElement()->Attribute("Type")));
    }

    /*for (auto it : m_ImageMap)
    {
        LOG(it.first);
    }*/

    return VDelegateInit(pXmlData);
}

TiXmlElement* BaseRenderComponent::VGenerateXml()
{
    return NULL;
}

// Avvisa la schermata che c'e' una nuova immagine da disegnare
void BaseRenderComponent::VPostInit()
{
    shared_ptr<SceneNode> pNode = GetSceneNode();
    if (pNode)
    {
        shared_ptr<EventData_New_Render_Component> pEvent(new EventData_New_Render_Component(m_pOwner->GetGUID(), pNode));
        IEventMgr::Get()->VTriggerEvent(pEvent);
    }

    m_pPositionComponent = m_pOwner->GetPositionComponent().get();
    assert(m_pPositionComponent != NULL);
}

void BaseRenderComponent::VOnChanged()
{

}

// Il nodo che si disegna, creato la prima volta che serve
shared_ptr<SceneNode> BaseRenderComponent::GetSceneNode()
{
    if (!m_pSceneNode)
    {
        m_pSceneNode = VCreateSceneNode();
    }

    return m_pSceneNode;
}

// Un'immagine dell'attore, dato il nome
weak_ptr<Image> BaseRenderComponent::GetImage(std::string imageName)
{
    if (m_ImageMap.count(imageName) > 0)
    {
        return m_ImageMap[imageName];
    }

    return weak_ptr<Image>();
}

weak_ptr<Image> BaseRenderComponent::GetImage(uint32 imageId)
{
    return weak_ptr<Image>();
}

// Vero se l'attore ha quell'immagine
bool BaseRenderComponent::HasImage(std::string imageName)
{
    if (m_ImageMap.count(imageName) > 0)
    {
        return true;
    }

    return false;
}

bool BaseRenderComponent::HasImage(int32 imageId)
{
    return false;
}

//=================================================================================================
// [ActorComponent::BaseRenderComponent::ActorRenderComponent]
// 
//      ActorRenderComponent
//
//=================================================================================================

ActorRenderComponent::ActorRenderComponent()
    :
    m_Alpha(255)
{
    // Tutto e' visibile, se non e' scritto il contrario
    m_IsVisible = true;
    m_IsMirrored = false;
    m_IsInverted = false;
    m_ZCoord = 0;
    m_ColorMod.r = m_ColorMod.g = m_ColorMod.b = m_ColorMod.a = 255;
}

bool ActorRenderComponent::VDelegateInit(TiXmlElement* pXmlData)
{
    if (TiXmlElement* pElem = pXmlData->FirstChildElement("Visible"))
    {
        if (std::string(pElem->GetText()) == "true")
        {
            m_IsVisible = true;
        }
        else
        {
            m_IsVisible = false;
        }
    }
    if (pXmlData->FirstChildElement("Mirrored") &&
        std::string(pXmlData->FirstChildElement("Mirrored")->GetText()) == "true")
    {
        m_IsMirrored = true;
    }
    if (pXmlData->FirstChildElement("Inverted") &&
        std::string(pXmlData->FirstChildElement("Inverted")->GetText()) == "true")
    {
        m_IsInverted = true;
    }
    if (TiXmlElement* pElem = pXmlData->FirstChildElement("ZCoord"))
    {
        m_ZCoord = std::stoi(pElem->GetText());
    }

    if (!m_IsVisible)
    {
        if (!m_ImageMap.empty())
        {
            m_CachedImage = m_ImageMap.begin()->second;
            m_IsCachedImageExpired = false;
        }
        else
        {
            LOG_WARNING("Invisible actor has no dummy image !");
        }
    }

    if (m_IsVisible)
    {
        if (m_ImageMap.empty())
        {
            LOG_WARNING("Creating actor render component without valid image.");
            return true;
        }
        m_CachedImage = m_ImageMap.begin()->second;
        m_IsCachedImageExpired = false;
    }

    // Rifa' i nomi delle immagini che non hanno "frame"
    if (m_ImageMap.begin()->first.find("frame") == std::string::npos)
    {
        ImageMap normalizedImageMap;
        int currImageIdx = 1;
        for (auto& it : m_ImageMap)
        {
            std::string imageKey = "frame" + Util::ConvertToThreeDigitsString(currImageIdx);
            normalizedImageMap.insert(std::make_pair(imageKey, it.second));
            currImageIdx++;
        }
        m_ImageMap.clear();
        m_ImageMap = normalizedImageMap;
    }

    //LOG("---------------------");

    return true;
}

// Il riquadro occupato dall'immagine, vuoto se non si vede
SDL_Rect ActorRenderComponent::VGetPositionRect()
{
    SDL_Rect positionRect = { 0 };

    if (!m_IsVisible)
    {
        return positionRect;
    }

    shared_ptr<Image> currentImage = GetCurrentImage().lock();
    if (!currentImage)
    {
        return positionRect;
    }

    Point position = m_pPositionComponent->GetPosition();

    positionRect = {
            (int)position.GetX() - currentImage->GetWidth() / 2 + (m_IsMirrored ? -currentImage->GetOffsetX() : currentImage->GetOffsetX()),
            (int)position.GetY() - currentImage->GetHeight() / 2 + (m_IsInverted ? -currentImage->GetOffsetY() : currentImage->GetOffsetY()),
            currentImage->GetWidth(),
            currentImage->GetHeight()
    };

    return positionRect;
}

int32 ActorRenderComponent::GetDepthOf(const shared_ptr<Actor>& pActor)
{
    ActorRenderComponent* pRender = pActor ? pActor->GetRawComponent<ActorRenderComponent>() : NULL;
    return pRender ? pRender->GetZCoord() : 0;
}

void ActorRenderComponent::PlaceAroundClaw(int32 offset, double feetY)
{
    static const int CLAW_FEET = 60;
    static const int BEHIND_CLAW = 101;

    StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor();
    if (!pClaw)
    {
        return;
    }

    // Due punti di tolleranza: sullo stesso pavimento si sta sempre davanti
    const bool bBehind = pClaw->GetPositionComponent()->GetY() + CLAW_FEET > feetY + 2;
    SetZCoord((int32)zIndexes::ClawActor + offset - (bBehind ? BEHIND_CLAW : 0));
}

// Cambia chi sta davanti e chi dietro
void ActorRenderComponent::SetZCoord(int32 zCoord)
{
    if (zCoord == m_ZCoord)
    {
        return;
    }
    m_ZCoord = zCoord;
    if (g_pApp->GetHumanView() && g_pApp->GetHumanView()->GetScene())
    {
        g_pApp->GetHumanView()->GetScene()->SetActorDepth(m_pOwner->GetGUID(), zCoord);
    }
}

shared_ptr<SceneNode> ActorRenderComponent::VCreateSceneNode()
{
    shared_ptr<PositionComponent> pPositionComponent = m_pOwner->GetPositionComponent();
    if (!pPositionComponent)
    {
        // senza posizione non si puo' disegnare
        return shared_ptr<SceneNode>();
    }

    Point pos(pPositionComponent->GetX(), pPositionComponent->GetY());
    // Le caselle del livello hanno profondita' zero: chi sta sotto zero va disegnato prima, insieme allo sfondo
    const RenderPass renderPass = m_ZCoord < 0 ? RenderPass_Background : RenderPass_Actor;
    shared_ptr<SceneNode> pActorNode(new SDL2ActorSceneNode(m_pOwner->GetGUID(), this, renderPass, pos, m_ZCoord));

    return pActorNode;
}

void ActorRenderComponent::VCreateInheritedXmlElements(TiXmlElement* pBaseElement)
{

}

void ActorRenderComponent::SetImage(std::string imageName) {
    m_CurrentImageName.assign(std::move(imageName));
    m_IsCachedImageExpired = true;
}

void ActorRenderComponent::UpdateCurrentImage() {
    // Trucco: solo 2, 3, 4
    /*if (m_pOwner->GetName() == "LEVEL_TORCH2")
    {
        imageName = imageName.substr(7);
        int num = std::stoi(imageName) + 1;
        imageName = ToStr(num);
    }
    else if (m_pOwner->GetName() == "Level4_SpringBoard")
    {
        imageName = imageName.substr(5);
    }*/

    // Soluzioni arrangiate
    /*if (m_pOwner->GetName() == "StaticImage")
    {
        LOG("Map:");
        for (auto& it : m_ImageMap)
        {
            LOG("Image: " + it.first);
        }
    }
    else */if (m_pOwner->GetName() == "Level6_GroundBlower")
    {
        SetAlpha(255);
    }

    m_IsCachedImageExpired = false;
    const auto image = m_ImageMap.find(m_CurrentImageName);
    if (m_ImageMap.end() != image)
    {
        m_CachedImage = image->second;
    }
    else
    {
        // Caso conosciuto: il forziere in alto sullo schermo
        if (m_CurrentImageName == "frame000")
        {
            return;
        }
        else if (m_pOwner->GetName() == "Level6_GroundBlower")
        {
            // A questo attore manca l'immagine vuota
            SetAlpha(0);
            return;
        }

        LOG("Actor: " + m_pOwner->GetName() + " ImageName: " + m_CurrentImageName);
        /*LOG("Images: ");
        for (auto im : m_ImageMap)
        {
            LOG("Image: " + im.first);
        }*/
        return;
        assert(false);

        // Prova 01, 02, 03...
        std::string newImageName = m_CurrentImageName.substr(6);
        if (m_ImageMap.count(newImageName) > 0)
        {
            LOG("Setting: " + newImageName);
            m_CachedImage = m_ImageMap[newImageName];
            return;
        }

        newImageName = m_CurrentImageName.substr(5);
        if (m_ImageMap.count(newImageName) > 0)
        {
            LOG("Setting: " + newImageName);
            m_CachedImage = m_ImageMap[newImageName];
            return;
        }

        LOG("NewImageName: " + newImageName);
        LOG_ERROR("Trying to set nonexistant image: " + m_CurrentImageName + " to render component of actor: " +
            m_pOwner->GetName());

        /*LOG("Actor has following images: ");
        for (auto iter : m_ImageMap)
        {
            LOG("Image: " + iter.first);
        }*/
    }
}

// L'immagine che si vede adesso
weak_ptr<Image> ActorRenderComponent::GetCurrentImage() {
    if (m_IsCachedImageExpired) {
        UpdateCurrentImage();
    }
    return m_CachedImage;
}

//=================================================================================================
// [ActorComponent::BaseRenderComponent::TilePlaneRenderComponent]
// 
//      TilePlaneRenderComponent
//
//=================================================================================================

void TilePlaneRenderComponent::ProcessMainPlaneTiles(const TileList& tileList)
{
    const int tilesCount = tileList.size();
    int currentTileIdx = 0;
    
    while (currentTileIdx < tilesCount)
    {
        TileList continuousTiles = GetAllContinuousTiles(tileList, currentTileIdx);
        assert(continuousTiles.size() >= 1);

        // Salta le caselle vuote
        if (continuousTiles[0] > -1)
        {
            int tileWidth = m_PlaneProperties.tilePixelWidth;
            TileInfo firstTileInfo = GetTileInfo(tileList, currentTileIdx);
            int currentX = firstTileInfo.x;
            int currentY = firstTileInfo.y;

            shared_ptr<EventData_Collideable_Tile_Created> pEvent(
                new EventData_Collideable_Tile_Created(firstTileInfo.tileId, currentX, currentY, continuousTiles.size()));
            IEventMgr::Get()->VTriggerEvent(pEvent);

            /*for (int tileId : continuousTiles)
            {
                shared_ptr<EventData_Collideable_Tile_Created> pEvent(
                    new EventData_Collideable_Tile_Created(tileId, currentX, currentY, 1));
                IEventMgr::Get()->VTriggerEvent(pEvent);

                currentX += tileWidth;
            }*/
        }

        currentTileIdx += continuousTiles.size();
    }
}

TileList TilePlaneRenderComponent::GetAllContinuousTiles(const TileList& tileList, int fromTileIdx)
{
    const int tilesCount = tileList.size();

    TileList continuousTileList;

    // La prima casella va sempre nell'elenco
    TileInfo currentTile = GetTileInfo(tileList, fromTileIdx);
    continuousTileList.push_back(currentTile.tileId);

    // La prima c'e' gia', si passa alla seguente
    int currentTileIdx = fromTileIdx + 1;

    // Aggiunge caselle finche' numero e Y sono uguali alla prima
    while (true)
    {
        // Tiene il conto, per non uscire dall'elenco
        if (currentTileIdx >= tilesCount)
        {
            break;
        }

        TileInfo nextTile = GetTileInfo(tileList, currentTileIdx);
        if ((nextTile.tileId == currentTile.tileId) && (nextTile.y == currentTile.y))
        {
            continuousTileList.push_back(nextTile.tileId);
            currentTile = nextTile;
            currentTileIdx++;
        }
        else
        {
            break;
        }
    }

    return continuousTileList;
}

// Numero e posizione di un quadretto dello sfondo
TileInfo TilePlaneRenderComponent::GetTileInfo(const TileList& tileList, int tileIdx)
{
    assert(tileIdx < (int)tileList.size());

    TileInfo tileInfo;

    tileInfo.tileId = tileList[tileIdx];
    tileInfo.x = (tileIdx * m_PlaneProperties.tilePixelWidth) % m_PlaneProperties.planePixelWidth;
    tileInfo.y = ((tileIdx / m_PlaneProperties.tilesOnAxisX) * m_PlaneProperties.tilePixelHeight) % m_PlaneProperties.planePixelHeight;

    return tileInfo;
}

bool TilePlaneRenderComponent::VDelegateInit(TiXmlElement* pXmlData)
{
    TiXmlElement* pPlaneProperties = pXmlData->FirstChildElement("PlaneProperties");
    if (!pPlaneProperties)
    {
        LOG_ERROR("Could not locate PlaneProperties.");
        return false;
    }

    // Dati del piano
    //-------------------------------------------------------------------------
    if (TiXmlElement* node = pPlaneProperties->FirstChildElement("PlaneName"))
    {
        m_PlaneProperties.name = node->GetText();
    }
    if (TiXmlElement* node = pPlaneProperties->FirstChildElement("MainPlane"))
    {
        m_PlaneProperties.isMainPlane = std::string(node->GetText()) == "true";
    }
    if (TiXmlElement* node = pPlaneProperties->FirstChildElement("NoDraw"))
    {
        m_PlaneProperties.isDrawable = std::string(node->GetText()) == "true";
    }
    if (TiXmlElement* node = pPlaneProperties->FirstChildElement("WrappedX"))
    {
        m_PlaneProperties.isWrappedX = std::string(node->GetText()) == "true";
    }
    if (TiXmlElement* node = pPlaneProperties->FirstChildElement("WrappedY"))
    {
        m_PlaneProperties.isWrappedY = std::string(node->GetText()) == "true";
    }
    if (TiXmlElement* node = pPlaneProperties->FirstChildElement("TileAutoSized"))
    {
        m_PlaneProperties.isTileAutosized = std::string(node->GetText()) == "true";
    }
    if (TiXmlElement* node = pPlaneProperties->FirstChildElement("TilePixelSize"))
    {
        node->Attribute("width", &m_PlaneProperties.tilePixelWidth);
        node->Attribute("height", &m_PlaneProperties.tilePixelHeight);
    }
    if (TiXmlElement* node = pPlaneProperties->FirstChildElement("PlanePixelSize"))
    {
        node->Attribute("width", &m_PlaneProperties.planePixelWidth);
        node->Attribute("height", &m_PlaneProperties.planePixelHeight);
    }
    if (TiXmlElement* node = pPlaneProperties->FirstChildElement("MoveSpeedPercentage"))
    {
        node->Attribute("x", &m_PlaneProperties.movementPercentX);
        node->Attribute("y", &m_PlaneProperties.movementPercentY);
    }
    if (TiXmlElement* node = pPlaneProperties->FirstChildElement("FillColor"))
    {
        m_PlaneProperties.fillColor = std::stoi(node->GetText());
    }
    if (TiXmlElement* node = pPlaneProperties->FirstChildElement("ZCoord"))
    {
        m_PlaneProperties.zCoord = std::stoi(node->GetText());
    }
    
    m_PlaneProperties.tilesOnAxisX = m_PlaneProperties.planePixelWidth / m_PlaneProperties.tilePixelWidth;
    m_PlaneProperties.tilesOnAxisY = m_PlaneProperties.planePixelHeight / m_PlaneProperties.tilePixelHeight;

    // Casella di riempimento, per il piano di sfondo

    WapPal* pPallette = g_pApp->GetCurrentPalette();
    assert(m_PlaneProperties.fillColor >= 0 && m_PlaneProperties.fillColor <= 255);
    WAP_ColorRGBA wapColor = pPallette->colors[m_PlaneProperties.fillColor];
    SDL_Color fillColor = { wapColor.r, wapColor.g, wapColor.b, wapColor.a };

    m_pFillImage.reset(Image::CreateImageFromColor(
        fillColor,
        m_PlaneProperties.tilePixelWidth,
        m_PlaneProperties.tilePixelHeight,
        g_pApp->GetRenderer()));
    assert(m_pFillImage != nullptr);

    //-------------------------------------------------------------------------
    // Mette le caselle del piano
    //-------------------------------------------------------------------------

    TiXmlElement* pTileElements = pXmlData->FirstChildElement("Tiles");
    if (!pTileElements)
    {
        LOG_ERROR("Tiles are missing.");
        return false;
    }
    PROFILE_CPU("PLANE CREATION");
    int32 tileIdx = 0;

    TileList tileList;
    for (TiXmlElement* pTileNode = pTileElements->FirstChildElement(); 
        pTileNode != NULL; 
        pTileNode = pTileNode->NextSiblingElement())
    {
        std::string tileFileName(pTileNode->GetText());

        // Tiene per un momento le caselle gia' messe
        int32 tileId = std::stoi(tileFileName);
        tileList.push_back(tileId);

        // Porta il numero a tre cifre, per esempio "2" -> "002" o "15" -> "015"
        if (tileFileName.length() == 1) 
        { 
            tileFileName = "00" + tileFileName; 
        }
        else if (tileFileName.length() == 2 &&
            !(g_pApp->GetGameLogic()->GetCurrentLevelData()->GetLevelNumber() == 1 && tileFileName == "74")) 
        { 
            tileFileName = "0" + tileFileName; 
        }

        auto findIt = m_ImageMap.find(tileFileName);
        if (findIt != m_ImageMap.end())
        {
            m_TileImageList.push_back(findIt->second.get());
        }
        else if (tileFileName == "0-1" || tileFileName == "-1")
        {
            m_TileImageList.push_back(NULL);
        }
        else if (m_PlaneProperties.name == "Background") // Colore di riempimento, solo per lo sfondo
        {
            assert(m_pFillImage != nullptr);

            m_TileImageList.push_back(m_pFillImage.get());
        }
        else if (m_PlaneProperties.name == "Front") // Quasi sempre un'immagine vuota nel piano davanti. Succede dal livello 7
        {
            m_TileImageList.push_back(NULL);
        }
        else if (m_PlaneProperties.name == "Action") // Immagine di riempimento? Succede dal livello 8
        {
            // Il colore di fondo va solo sui riquadri "pieni"; quelli senza immagine non si disegnano
            m_TileImageList.push_back(tileId == (int32)0xEEEEEEEE ? m_pFillImage.get() : NULL);
        }
        else
        {
            LOG_ERROR("Could not find plane tile: " + tileFileName + " on plane: " + m_PlaneProperties.name);
            return false;
        }

        tileIdx++;
    }

    if (m_PlaneProperties.isMainPlane)
    {
        g_pApp->GetGameLogic()->SetLevelSize(Point(m_PlaneProperties.planePixelWidth, m_PlaneProperties.planePixelHeight));
        ProcessMainPlaneTiles(tileList);
    }

    if (m_TileImageList.empty())
    {
        LOG_ERROR("No tiles on plane were loaded.");
        return false;
    }

    // I piani che si ripetono sono "infiniti". SDL3 (anche tramite sdl2-compat) rifiuta
    // i rettangoli che arrivano a INT_MAX / 2: con INT32_MAX SDL_HasIntersection direbbe
    // sempre di no e il piano non si vedrebbe mai.
    const int wrappedPlaneSize = 1 << 28;

    // Si ripetono anche in negativo, cosi' si vedono pure a sinistra e sopra l'inizio del livello
    int planeX = 0;
    int planeY = 0;
    int planeWidth = m_PlaneProperties.planePixelWidth;
    int planeHeight = m_PlaneProperties.planePixelHeight * 2;
    if (m_PlaneProperties.isWrappedX)
    {
        planeX = -wrappedPlaneSize / 2;
        planeWidth = wrappedPlaneSize;
    }
    if (m_PlaneProperties.isWrappedY)
    {
        planeY = -wrappedPlaneSize / 2;
        planeHeight = wrappedPlaneSize;
    }

    m_PositionRect = { planeX, planeY, planeWidth, planeHeight };

    return true;
}

SDL_Rect TilePlaneRenderComponent::VGetPositionRect()
{
    return m_PositionRect;
}

shared_ptr<SceneNode> TilePlaneRenderComponent::VCreateSceneNode()
{
    shared_ptr<PositionComponent> pPositionComponent = m_pOwner->GetPositionComponent();
    if (!pPositionComponent)
    {
        // senza posizione non si puo' disegnare
        return shared_ptr<SceneNode>();
    }

    RenderPass renderPass;
    if (m_PlaneProperties.name == "Background")
    {
        renderPass = RenderPass_Background;
    }
    else if (m_PlaneProperties.name == "Action")
    {
        renderPass = RenderPass_Action;
    }
    else if (m_PlaneProperties.name == "Front")
    {
        renderPass = RenderPass_Foreground;
    }
    else
    {
        LOG_ERROR("Unknown plane name: " + m_PlaneProperties.name + " - cannot assign corrent render pass");
        return shared_ptr<SceneNode>();
    }

    Point pos(pPositionComponent->GetX(), pPositionComponent->GetY());
    shared_ptr<SceneNode> pTilePlaneNode(new SDL2TilePlaneSceneNode(m_pOwner->GetGUID(), this, renderPass, pos));

    return pTilePlaneNode;
}

void TilePlaneRenderComponent::VCreateInheritedXmlElements(TiXmlElement* pBaseElement)
{

}

//=================================================================================================
// [ActorComponent::BaseRenderComponent::ActorRenderComponent::HUDRenderComponent]
// 
//      HUDRenderComponent
//
//=================================================================================================

HUDRenderComponent::HUDRenderComponent()
    :
    m_IsAnchoredRight(false),
    m_IsAnchoredBottom(false)
{ }

bool HUDRenderComponent::VDelegateInit(TiXmlElement* pXmlData)
{
    if (!ActorRenderComponent::VDelegateInit(pXmlData))
    {
        return false;
    }

    if (TiXmlElement* pElem = pXmlData->FirstChildElement("AnchorRight"))
    {
        m_IsAnchoredRight = std::string(pElem->GetText()) == "true";
    }
    if (TiXmlElement* pElem = pXmlData->FirstChildElement("AnchorBottom"))
    {
        m_IsAnchoredBottom = std::string(pElem->GetText()) == "true";
    }
    if (TiXmlElement* pElem = pXmlData->FirstChildElement("HUDElementKey"))
    {
        m_HUDElementKey = pElem->GetText();
    }

    return true;
}

SDL_Rect HUDRenderComponent::VGetPositionRect()
{
    // Trucco: sempre visibile
    return { 0, 0, 1000000, 1000000 };
}

shared_ptr<SceneNode> HUDRenderComponent::VCreateSceneNode()
{
    shared_ptr<PositionComponent> pPositionComponent = m_pOwner->GetPositionComponent();
    if (!pPositionComponent)
    {
        // senza posizione non si puo' disegnare
        return shared_ptr<SceneNode>();
    }

    Point pos(pPositionComponent->GetX(), pPositionComponent->GetY());
    shared_ptr<SDL2HUDSceneNode> pHUDNode(new SDL2HUDSceneNode(m_pOwner->GetGUID(), this, RenderPass_HUD, pos, IsVisible()));

    shared_ptr<EventData_New_HUD_Element> pEvent(new EventData_New_HUD_Element(m_pOwner->GetGUID(), m_HUDElementKey, pHUDNode));
    IEventMgr::Get()->VTriggerEvent(pEvent);

    return pHUDNode;
}

void HUDRenderComponent::VCreateInheritedXmlElements(TiXmlElement* pBaseElement)
{

}
