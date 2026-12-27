#include <cmath>
#include <SDL2/SDL.h>
#include "Scene.h"
#include "TilePlaneSceneNode.h"
#include "../Actor/Components/RenderComponent.h"
#include "../Graphics2D/Image.h"
#include "../GameApp/BaseGameApp.h"

SDL2TilePlaneSceneNode::SDL2TilePlaneSceneNode(const uint32 actorId,
    BaseRenderComponent* pRenderComponent,
    RenderPass renderPass,
    Point position)
    // Le caselle si disegnano sempre prima degli oggetti dello stesso gruppo, qualunque profondita' abbiano:
    // nell'originale i pali dell'arena del livello 13 stanno a -1000 e si vedono davanti allo sfondo
    : SceneNode(actorId, pRenderComponent, renderPass, position, INT32_MIN)
{

}

SDL2TilePlaneSceneNode::~SDL2TilePlaneSceneNode()
{

}

void SDL2TilePlaneSceneNode::VRender(Scene* pScene)
{
    TilePlaneRenderComponent* pRenderComponent = static_cast<TilePlaneRenderComponent*>(m_pRenderComponent);

    const TilePlaneProperties* pProperties = pRenderComponent->GetTilePlaneProperties();
    const TileImageList* pImageList = pRenderComponent->GetTileImageList();

    // MPTOPLESS, MPMIDLESS e MPBOTLESS
    const GameCheats* pCheats = g_pApp->GetGameCheats();
    if ((pProperties->isMainPlane && pCheats->hideMain) ||
        (!pProperties->isMainPlane && pProperties->name == "Front" && (pCheats->hideFront || !g_pApp->GetGameConfig()->frontLayer)) ||
        (!pProperties->isMainPlane && pProperties->name != "Front" && pCheats->hideBack))
    {
        return;
    }

    shared_ptr<CameraNode> camera = pScene->GetCamera();
    SDL_Renderer* renderer = pScene->GetRenderer();

    // Multiple times user variables
    int32 tilePixelWidth = pProperties->tilePixelWidth;
    int32 tilePixelHeight = pProperties->tilePixelHeight;

    const int32_t numTilesPadding = 0;

    const SDL_Rect cameraRect = camera->GetCameraRect();

    float movementRatioX = pProperties->movementPercentX / 100.0f;
    float movementRatioY = pProperties->movementPercentY / 100.0f;

    // Come nel gioco originale la percentuale si applica al centro dello schermo, non all'angolo:
    // altrimenti nell'arena del livello 13 si vede il nero sotto lo sfondo
    float halfWidth = cameraRect.w / 2;
    float halfHeight = cameraRect.h / 2;
    float parallaxCameraPosX = cameraRect.x;
    float parallaxCameraPosY = cameraRect.y;
    if (!pProperties->isMainPlane)
    {
        // Gli altri strati seguono quello che si guarda anche quando l'inquadratura e' ferma al bordo del livello,
        // e chi non si ripete si ferma al proprio bordo (posizioni lette nella memoria dell'originale)
        const Point wanted = camera->GetWantedPosition();
        parallaxCameraPosX = std::floor((std::floor(wanted.x) + halfWidth) * movementRatioX - halfWidth);
        parallaxCameraPosY = std::floor((std::floor(wanted.y) + halfHeight) * movementRatioY - halfHeight);
        if (!pProperties->isWrappedX)
        {
            parallaxCameraPosX = (std::max)(0.0f, (std::min)(parallaxCameraPosX, (float)(pProperties->planePixelWidth - cameraRect.w)));
        }
        if (!pProperties->isWrappedY)
        {
            parallaxCameraPosY = (std::max)(0.0f, (std::min)(parallaxCameraPosY, (float)(pProperties->planePixelHeight - cameraRect.h)));
        }
    }

    // floor, so that a camera left of / above the plane origin starts at a negative tile
    int32_t startCol = (int32_t)std::floor(parallaxCameraPosX / tilePixelWidth) - numTilesPadding;
    int32_t startRow = (int32_t)std::floor(parallaxCameraPosY / tilePixelHeight) - numTilesPadding;

    // We need to add 2 due to startCol/startRow + colTilesToRender/rowTilesToRender float->int casting
    int32_t colTilesToRender = (uint32_t)(cameraRect.w / tilePixelWidth) + 2 + numTilesPadding;
    int32_t rowTilesToRender = (uint32_t)(cameraRect.h / tilePixelHeight) + 2 + numTilesPadding;

    // Some planes (Back, Front) repeat themselves, which means they can be rendered
    // even when out of bounds
    int32_t maxTileIdxX = pProperties->tilesOnAxisX;
    int32_t maxTileIdxY = pProperties->tilesOnAxisY;
    int32_t minTileIdxX = 0;
    int32_t minTileIdxY = 0;
    if (pProperties->isWrappedX)
    {
        maxTileIdxX = INT32_MAX;
        minTileIdxX = INT32_MIN;
    }
    if (pProperties->isWrappedY)
    {
        maxTileIdxY = INT32_MAX;
        minTileIdxY = INT32_MIN;
    }

    // Wrapped tile index, also for negative rows/columns
    auto wrapIndex = [](int32_t idx, int32_t count) { return ((idx % count) + count) % count; };

    int32_t row, col;
    for (row = startRow; row < (startRow + rowTilesToRender) && row <= maxTileIdxY; row++)
    {
        if (row < minTileIdxY)
        {
            continue;
        }
        const int rowTileIndex = wrapIndex(row, pProperties->tilesOnAxisY);

        for (col = startCol; col < (startCol + colTilesToRender) && col <= maxTileIdxX; col++)
        {
            // Dont render anything out of bounds
            if (col < minTileIdxX)
            {
                continue;
            }
            const int colTileIndex = wrapIndex(col, pProperties->tilesOnAxisX);

            Image* image = (*pImageList)[rowTileIndex * pProperties->tilesOnAxisX + colTileIndex];

            if (image && image->GetTexture() != NULL)
            {
                int32_t x = col * tilePixelWidth - parallaxCameraPosX;
                int32_t y = row * tilePixelHeight - parallaxCameraPosY;
                SDL_Rect tileRect = { x,
                    y,
                    tilePixelWidth,
                    tilePixelHeight };

                SDL_RenderCopy(renderer, image->GetTexture(), NULL, &tileRect);
            }
        }
    }
}
