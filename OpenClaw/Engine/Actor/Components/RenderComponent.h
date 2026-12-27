#ifndef RENDERCOMPONENT_H_
#define RENDERCOMPONENT_H_

#include "../../SharedDefines.h"
#include "../ActorComponent.h"

class Image;
typedef std::map<std::string, shared_ptr<Image>> ImageMap;

//=================================================================================================
// BaseRenderComponent
//

class PositionComponent;
class SceneNode;
// Quello che hanno in comune le cose che si disegnano
class BaseRenderComponent : public ActorComponent
{
public:
    virtual bool VInit(TiXmlElement* data) override;
    virtual TiXmlElement* VGenerateXml() override;
    virtual void VPostInit() override;
    virtual void VOnChanged() override;

    weak_ptr<Image> GetImage(std::string imageName);
    weak_ptr<Image> GetImage(uint32 imageId);
    bool HasImage(std::string imageName);
    bool HasImage(int32 imageId);

    uint32 GetImagesCount() const { return m_ImageMap.size(); }

    // Posizione e dimensioni dell'attore
    virtual SDL_Rect VGetPositionRect() = 0;

    shared_ptr<SceneNode> GetScneNodePublicTest() { return GetSceneNode(); }

protected:
    // legge i dati per il disegno (quelli nel nodo <SceneNode>)
    virtual bool VDelegateInit(TiXmlElement* pData) { return true; }
    virtual shared_ptr<SceneNode> VCreateSceneNode(void) = 0;  // crea il nodo giusto per la scena

    // per l'editor
    virtual TiXmlElement* VCreateBaseElement(void) { return NULL; /*return new TiXmlElement(VGetName());*/ }
    virtual void VCreateInheritedXmlElements(TiXmlElement* pBaseElement) = 0;

    ImageMap m_ImageMap;

    shared_ptr<SceneNode> m_pSceneNode;

    PositionComponent* m_pPositionComponent;

private:
    shared_ptr<SceneNode> GetSceneNode();
};

//=================================================================================================


//=================================================================================================
// ActorRenderComponent
//

class ActorRenderComponent : public BaseRenderComponent
{
public:
    ActorRenderComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VDelegateInit(TiXmlElement* pXmlData) override;

    virtual SDL_Rect VGetPositionRect() override;

    // Prima era molto lento: a ogni giro tutti gli attori, anche quelli invisibili, cercavano
    // la loro immagine. Ora la si cerca solo quando qualcuno chiama GetCurrentImage.
    weak_ptr<Image> GetCurrentImage();
    void SetImage(std::string imageName);
    const std::string& GetImageName() const { return m_CurrentImageName; }

    void SetMirrored(bool mirrored) { m_IsMirrored = mirrored; }

    inline void SetVisible(bool visible) { m_IsVisible = visible; }
    inline bool IsVisible() { return m_IsVisible; }
    inline bool IsMirrored() { return m_IsMirrored; }
    inline bool IsInverted() { return m_IsInverted; }
    // Alone di luce: schiarisce quello che ha dietro
    inline bool IsGlow() { return m_bIsGlow; }
    inline void SetGlow(bool bIsGlow) { m_bIsGlow = bIsGlow; }
    inline int32 GetZCoord() { return m_ZCoord; }
    void SetZCoord(int32 zCoord);
    // Chi ha i piedi piu' in alto di Claw gli passa dietro, gli altri gli stanno davanti
    void PlaceAroundClaw(int32 offset, double feetY);
    // Profondita' di un oggetto qualunque, zero se non si disegna
    static int32 GetDepthOf(const shared_ptr<Actor>& pActor);
    // Quanto piu' in basso disegnarlo: l'oggetto vero e la telecamera restano dove sono
    int GetDrawOffsetY() const { return m_DrawOffsetY; }
    void SetDrawOffsetY(int offsetY) { m_DrawOffsetY = offsetY; }
    inline int GetAlpha() { return m_Alpha; }
    inline void SetAlpha(int alpha) { m_Alpha = alpha; }
    inline SDL_Color GetColorMod() { return m_ColorMod; }
    void SetColorMod(const SDL_Color& color) { m_ColorMod = color; }

protected:
    virtual shared_ptr<SceneNode> VCreateSceneNode() override;

    // Per l'editor
    virtual void VCreateInheritedXmlElements(TiXmlElement* pBaseElement) override;

    void UpdateCurrentImage();

    shared_ptr<Image> m_CachedImage;
    std::string m_CurrentImageName;
    bool m_IsCachedImageExpired;

private:
    bool m_IsVisible;
    bool m_IsMirrored;
    bool m_IsInverted;
    int m_Alpha;
    SDL_Color m_ColorMod;
    int32 m_ZCoord;
    bool m_bIsGlow = false;
    int m_DrawOffsetY = 0;
};

//=================================================================================================


//=================================================================================================
// TilePlaneRenderComponent
//

enum TilePlaneRenderPosition
{
    TilePlaneRenderPosition_Background,
    TilePlaneRenderPosition_Action,
    TilePlaneRenderPosition_Foreground
};

typedef std::vector<Image*> TileImageList;

// Un piano dello sfondo: misure, velocita' con cui scorre, colore del vuoto
struct TilePlaneProperties
{
    std::string name;

    int tilePixelWidth;
    int tilePixelHeight;

    int tilesOnAxisX;
    int tilesOnAxisY;

    int planePixelWidth;
    int planePixelHeight;

    int movementPercentX;
    int movementPercentY;

    int fillColor;

    int zCoord;

    bool isMainPlane;
    bool isDrawable;
    bool isWrappedX;
    bool isWrappedY;
    bool isTileAutosized;
};

// Struttura di aiuto
struct TileInfo
{
    int tileId;
    int x;
    int y;
};

typedef std::vector<int> TileList;
// Disegna un piano del livello, fatto di quadretti
class TilePlaneRenderComponent : public BaseRenderComponent
{
public:
    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VDelegateInit(TiXmlElement* pXmlData) override;

    virtual SDL_Rect VGetPositionRect() override;

    const TilePlaneProperties* const GetTilePlaneProperties() const { return &m_PlaneProperties; }
    const TileImageList* const GetTileImageList() const { return &m_TileImageList; }

protected:
    virtual shared_ptr<SceneNode> VCreateSceneNode() override;

    // Per l'editor
    virtual void VCreateInheritedXmlElements(TiXmlElement* pBaseElement) override;

private:
    void ProcessMainPlaneTiles(const TileList& tileList);
    TileList GetAllContinuousTiles(const TileList& tileList, int fromTileIdx);
    TileInfo GetTileInfo(const TileList& tileList, int tileIdx);

    // Sfondo, azione, primo piano
    TilePlaneRenderPosition m_RenderLocation;

    std::string m_PlaneName;

    TilePlaneProperties m_PlaneProperties;

    // Tutte le caselle in fila, da in alto a sinistra a in basso a destra
    TileImageList m_TileImageList;

    // Colore di riempimento
    shared_ptr<Image> m_pFillImage;

    // Fin dove arriva questo piano
    SDL_Rect m_PositionRect;
};

//=================================================================================================

//=================================================================================================
// HUDRenderComponent
//

class HUDRenderComponent : public ActorRenderComponent
{
public:
    HUDRenderComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }
    virtual bool VDelegateInit(TiXmlElement* pXmlData) override;

    virtual SDL_Rect VGetPositionRect() override;

    bool IsAnchoredRight() { return m_IsAnchoredRight; }
    bool IsAnchoredBottom() { return m_IsAnchoredBottom; }

protected:
    virtual shared_ptr<SceneNode> VCreateSceneNode() override;

    // Per l'editor
    virtual void VCreateInheritedXmlElements(TiXmlElement* pBaseElement) override;

private:
    bool m_IsAnchoredRight;
    bool m_IsAnchoredBottom;
    std::string m_HUDElementKey;
};

//=================================================================================================

#endif
