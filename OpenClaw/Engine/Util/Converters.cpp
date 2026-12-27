#include <set>
#include "Converters.h"
#include "../GameApp/BaseGameApp.h"
#include "../GameApp/BaseGameLogic.h"
#include "../Resource/ResourceCache.h"
#include "../Events/Events.h"
#include "../Actor/Components/EnemyAI/EnemyBrain.h"
#include "../Network/Race.h"

void FixupWwdObject(WwdObject* pObj, int levelNumber);

// Quanto lontano dal centro della telecamera l'oggetto resta sveglio, come nell'originale
// Chi sta davanti e chi dietro, come nell'originale (valori letti nella sua memoria). I personaggi hanno sempre la
// loro profondita'; gli altri oggetti usano quella scritta nel livello, e se e' zero una fissa per ogni tipo
static void SetDepth(TiXmlElement* pActorElem, const std::string& logic, int levelDepth)
{
    static const std::map<std::string, int> s_Always = {
        { "Aquatis", 4010 }, { "BearSailor", 4010 }, { "Chameleon", 4010 }, { "CrazyHook", 4010 },
        { "CutThroat", 4010 }, { "Fish", 4000 }, { "HermitCrab", 4015 }, { "Katherine", 4010 },
        { "LavaGeyser", 8005 }, { "LavaHand", 8005 }, { "Marrow", 4010 }, { "Mercat", 4010 },
        { "Officer", 4010 }, { "Omar", 4101 }, { "Parrot", 8500 }, { "PegLeg", 4010 }, { "PowderKeg", 4020 },
        { "PunkRat", 3800 }, { "Rat", 4005 }, { "Raux", 4010 }, { "RedTailPirate", 4010 },
        { "RobberThief", 4010 }, { "Seagull", 8500 }, { "Siren", 4010 }, { "Soldier", 4010 },
        { "Tentacle", 4000 }, { "TigerGuard", 4010 }, { "TownGuard1", 4010 }, { "TownGuard2", 4010 },
        { "Wolvington", 4010 }
    };
    static const std::map<std::string, int> s_WhenZero = {
        { "AmmoPowerup", 1000 }, { "AniRope", 3990 }, { "BehindAniCandy", 990 }, { "BehindCandy", 990 },
        { "BossWarp", 1000 }, { "CrabNest", 1 }, { "CrumblingPeg", 2000 }, { "CursePowerup", 1000 },
        { "Elevator", 2000 }, { "EndOfLevelPowerup", 1000 }, { "FloorSpike", 2000 }, { "FloorSpike2", 2000 },
        { "FloorSpike3", 2000 }, { "FloorSpike4", 2000 }, { "FrontCandy", 5100 }, { "GlitterlessPowerup", 1000 },
        { "GooCoverup", 8010 }, { "HealthPowerup", 1000 }, { "MagicPowerup", 1000 }, { "SawBlade", 2000 },
        { "SawBlade2", 2000 }, { "SawBlade3", 2000 }, { "SawBlade4", 2000 }, { "SkullCannon", 3990 },
        { "SpecialPowerup", 1000 }, { "SpringBoard", 2000 }, { "StartSteppingStone", 2000 },
        { "SteppingStone", 2000 }, { "SteppingStone2", 2000 }, { "SteppingStone3", 2000 },
        { "SteppingStone4", 2000 }, { "TogglePeg", 2000 }, { "TogglePeg2", 2000 }, { "TogglePeg3", 2000 },
        { "TProjectile", 4010 }, { "TogglePeg4", 2000 }, { "TowerCannonLeft", 3990 }, { "TowerCannonRight", 3990 },
        { "TreasurePowerup", 1000 }
    };

    // Le casse si regolano da sole; Codarossa e il suo vento hanno una scena tutta loro
    if (logic.find("Crate") != std::string::npos || logic == "RedTail" || logic == "RedTailWind" || logic == "Gabriel")
    {
        return;
    }
    TiXmlElement* pRender = pActorElem->FirstChildElement("ActorRenderComponent");
    if (!pRender)
    {
        return;
    }

    int depth = levelDepth;
    const auto always = s_Always.find(logic);
    const auto whenZero = s_WhenZero.find(logic);
    if (always != s_Always.end())
    {
        depth = always->second;
    }
    else if (depth == 0 && whenZero != s_WhenZero.end())
    {
        depth = whenZero->second;
    }
    else if (logic == "BreakPlank")
    {
        depth++;
    }

    // Puo' essercene piu' d'una: vince la prima, quindi resta solo quella
    while (TiXmlElement* pOld = pRender->FirstChildElement("ZCoord"))
    {
        pRender->RemoveChild(pOld);
    }
    XML_ADD_TEXT_ELEMENT("ZCoord", ToStr(depth).c_str(), pRender);
}

static void SetZone(TiXmlElement* pActorElem, const std::string& logic)
{
    static const std::set<std::string> s_Far = {
        "Aquatis", "AquatisDynamite", "Elevator", "Gabriel", "OneWayStartElevator", "OneWayTriggerElevator",
        "PathElevator", "RedTail", "RedTailWind", "SpringBoard", "StartElevator", "TriggerElevator",
        "WaterRock"
    };
    static const std::set<std::string> s_Middle = {
        "AniRope", "AquatisCrack", "AquatisStalactite", "BearSailor", "BossStager", "BossWarp", "BreakPlank",
        "CannonButton", "CannonSwitch", "CaptainClaw", "Chameleon", "ClawDialogSound", "CrazyHook",
        "CutThroat", "DoNothingNormal", "EnemyDialogSound", "Fish", "GabrielCannon", "GooCoverup", "GooVent",
        "GroundCannon", "HermitCrab", "Katherine", "Laser", "LavaHand", "Marrow", "MarrowFloor", "Mercat",
        "Officer", "Omar", "OmarShield", "Parrot", "PegLeg", "PunkRat", "Rat", "Raux", "RedTailPirate",
        "RobberThief", "Seagull", "SinglePlank", "Siren", "SkullCannon", "Soldier", "Stalactite",
        "TProjectile", "Tentacle", "TigerGuard", "TowerCannonLeft", "TowerCannonRight", "TownGuard1",
        "TownGuard2", "Wolvington"
    };
    // I suoni di ambiente non dormono mai: decidono loro quando si sentono
    if (logic.find("AmbientSound") != std::string::npos)
    {
        return;
    }

    const bool bFar = s_Far.count(logic) != 0;
    const bool bMiddle = s_Middle.count(logic) != 0;
    pActorElem->SetAttribute("ZoneWidth", bFar ? 1280 : bMiddle ? 800 : 415);
    pActorElem->SetAttribute("ZoneHeight", bFar ? 960 : bMiddle ? 600 : 311);
}

// Dove poggia Claw su ogni piattaforma, livello per livello. Misure prese dall'originale
static void SetPlatform(TiXmlElement* pActorElem, const std::string& logic, const std::string& imageSet, int level)
{
    struct Shape { int left; int top; int right; };
    static const Shape s_Elevators[15] = { { -44, -8, 46 },
        { -32, -8, 36 }, { -44, -8, 46 }, { -34, -16, 36 }, { -44, -18, 46 }, { -27, -5, 27 }, { -36, -3, 35 }, { -60, 70, 74 },
        { -44, -8, 46 }, { -44, -8, 46 }, { -88, -20, 94 }, { -32, -6, 30 }, { -22, -18, 18 }, { -44, -8, 46 }, { -34, -6, 23 } };
    Shape shape;
    if (logic == "MarrowFloor")
    {
        shape = { -88, -20, 94 };
    }
    else if (logic.find("Elevator") != std::string::npos)
    {
        shape = s_Elevators[level];
        // Due livelli hanno anche un montacarichi di forma diversa
        if (level == 10 && imageSet == "LEVEL_ELEVATOR1") { shape = { -44, -8, 46 }; }
        else if (level == 4 && imageSet == "LEVEL_STEPPINGSTONE") { shape = { -16, -1, 16 }; }
    }
    else if (logic.compare(0, 9, "TogglePeg") == 0)
    {
        shape = { -24, -8, 24 };
        if (level == 2) { shape = { -24, -6, 38 }; }
        else if (level == 5) { shape = { -27, -6, 25 }; }
        else if (level == 8) { shape = { -24, -8, 32 }; }
        else if (level == 11) { shape = { -32, -6, 30 }; }
        else if (level == 14) { shape = { -34, -6, 24 }; }
    }
    else if (logic.compare(0, 12, "CrumblingPeg") == 0)
    {
        shape = { -24, -46, 24 };
        if (level == 6) { shape = { -36, -32, 35 }; }
    }
    else if (logic.compare(0, 13, "SteppingStone") == 0)
    {
        shape = { -16, -1, 16 };
        if (level == 7) { shape = { -7, -10, 22 }; }
        else if (level == 8) { shape = { -24, -10, 30 }; }
    }
    else if (logic == "SpringBoard")
    {
        shape = { -32, 10, 24 };
        if (level == 7 || level == 12) { shape = { -24, 89, 23 }; }
        else if (level == 9) { shape = { -24, 0, 22 }; }
    }
    else if (logic == "WaterRock")
    {
        shape = { -25, 90, 25 };
    }
    else
    {
        return;
    }
    pActorElem->SetAttribute("PlatformLeft", shape.left);
    pActorElem->SetAttribute("PlatformTop", shape.top);
    pActorElem->SetAttribute("PlatformRight", shape.right);
}

TiXmlElement* WwdToXml(WapWwd* wapWwd, int levelNumber)
{
    EnemyBrain::ClearJumpSwitches();

    PROFILE_CPU("WWD->XML");
    TiXmlDocument xmlDoc;

    //----- [Level]
    TiXmlElement* root = new TiXmlElement("Level");
    //xmlDoc.LinkEndChild(root);

    //---- [Level::LevelProperties]
    TiXmlElement* levelProperties = new TiXmlElement("LevelProperties");
    root->LinkEndChild(levelProperties);

    XML_ADD_TEXT_ELEMENT("LevelName", wapWwd->properties.levelName, levelProperties);
    XML_ADD_TEXT_ELEMENT("Author", wapWwd->properties.author, levelProperties);
    XML_ADD_TEXT_ELEMENT("Created", wapWwd->properties.birth, levelProperties);
    XML_ADD_TEXT_ELEMENT("RezFile", wapWwd->properties.rezFile, levelProperties);
    XML_ADD_TEXT_ELEMENT("TileDirectory", wapWwd->properties.imageDirectoryPath, levelProperties);
    XML_ADD_TEXT_ELEMENT("Palette", wapWwd->properties.rezPalettePath, levelProperties);
    XML_ADD_TEXT_ELEMENT("LaunchApp", wapWwd->properties.launchApp, levelProperties);
    XML_ADD_TEXT_ELEMENT("ImageSet1", wapWwd->properties.imageSet1, levelProperties);
    XML_ADD_TEXT_ELEMENT("ImageSet2", wapWwd->properties.imageSet2, levelProperties);
    XML_ADD_TEXT_ELEMENT("ImageSet3", wapWwd->properties.imageSet3, levelProperties);
    XML_ADD_TEXT_ELEMENT("ImageSet4", wapWwd->properties.imageSet4, levelProperties);
    XML_ADD_TEXT_ELEMENT("Prefix1", wapWwd->properties.prefix1, levelProperties);
    XML_ADD_TEXT_ELEMENT("Prefix2", wapWwd->properties.prefix1, levelProperties);
    XML_ADD_TEXT_ELEMENT("Prefix3", wapWwd->properties.prefix1, levelProperties);
    XML_ADD_TEXT_ELEMENT("Prefix4", wapWwd->properties.prefix1, levelProperties);

    XML_ADD_TEXT_ELEMENT("UseZCoords", ToStr((wapWwd->properties.flags & 2) != 0).c_str(), levelProperties);

    TiXmlElement* spawnPos = new TiXmlElement("Spawn");
    spawnPos->SetAttribute("x", wapWwd->properties.startX);
    spawnPos->SetAttribute("y", wapWwd->properties.startY);
    levelProperties->LinkEndChild(spawnPos);

    XML_ADD_TEXT_ELEMENT("PlanesCount", ToStr(wapWwd->properties.numPlanes).c_str(), levelProperties);

    TiXmlElement* tileDescRootElem = new TiXmlElement("TileDescriptions");
    levelProperties->LinkEndChild(tileDescRootElem);
    int numTileDescriptions = wapWwd->tileDescriptionsCount;
    for (int tileDescIdx = 0; tileDescIdx < numTileDescriptions; tileDescIdx++)
    {
        WwdTileDescription& wwdTileDesc = wapWwd->tileDescriptions[tileDescIdx];

        TiXmlElement* tileDescElem = new TiXmlElement("TileDescription");
        tileDescRootElem->LinkEndChild(tileDescElem);

        XML_ADD_TEXT_ELEMENT("TileId", ToStr(tileDescIdx).c_str(), tileDescElem);
        XML_ADD_2_PARAM_ELEMENT("Size", "width", wwdTileDesc.width, "height", wwdTileDesc.height, tileDescElem);

        // Le caselle sotto le assi che si rompono: per la fisica ci pensa l'asse, vedi CollideableTileCreatedDelegate
        if ((levelNumber == 5 && tileDescIdx == 509) || (levelNumber == 11 && tileDescIdx == 39))
        {
            tileDescElem->SetAttribute("UnderPlank", "true");
        }

        if (wwdTileDesc.type == WAP_TILE_TYPE_SINGLE)
        {
            XML_ADD_TEXT_ELEMENT("Type", "single", tileDescElem);
            XML_ADD_TEXT_ELEMENT("InsideAttrib", ToStr(wwdTileDesc.insideAttrib).c_str(), tileDescElem);
            TiXmlElement* rectElem = new TiXmlElement("TileRect");
            rectElem->SetAttribute("left", 0);
            rectElem->SetAttribute("top", 0);
            rectElem->SetAttribute("right", wwdTileDesc.width);
            rectElem->SetAttribute("bottom", wwdTileDesc.height);
            tileDescElem->LinkEndChild(rectElem);
        }
        else
        {
            XML_ADD_TEXT_ELEMENT("Type", "double", tileDescElem);
            XML_ADD_TEXT_ELEMENT("InsideAttrib", ToStr(wwdTileDesc.insideAttrib).c_str(), tileDescElem);
            XML_ADD_TEXT_ELEMENT("OutsideAttrib", ToStr(wwdTileDesc.outsideAttrib).c_str(), tileDescElem);
            TiXmlElement* rectElem = new TiXmlElement("TileRect");
            rectElem->SetAttribute("left", wwdTileDesc.rect.left);
            rectElem->SetAttribute("top", wwdTileDesc.rect.top);
            rectElem->SetAttribute("right", wwdTileDesc.rect.right);
            rectElem->SetAttribute("bottom", wwdTileDesc.rect.bottom);
            tileDescElem->LinkEndChild(rectElem);
        }
    }

    // Defalt
    int mainPlaneIdx = -1;

    std::string tileRootDirPath = wapWwd->properties.imageDirectoryPath;
    std::replace(tileRootDirPath.begin(), tileRootDirPath.end(), '\\', '/');
    // Level 2 does not have /LEVEL2/TILES but only LEVEL2/TILES
    if (tileRootDirPath[0] != '/')
    {
        tileRootDirPath.insert(0, "/");
    }

    //---- [Level::Actor type=Plane]
    for (uint16 planeIdx = 0; planeIdx < wapWwd->properties.numPlanes; ++planeIdx)
    {
        WwdPlane wwdPlane = wapWwd->planes[planeIdx];

        TiXmlElement* plane = new TiXmlElement("Actor");
        plane->SetAttribute("Type", "Plane");
        root->LinkEndChild(plane);

        //---- [Level::Actor::PositionComponent::Images]
        INSERT_POSITION_COMPONENT(0, 0, plane);

        TiXmlElement* planeRenderComponentElem = new TiXmlElement("TilePlaneRenderComponent");
        plane->LinkEndChild(planeRenderComponentElem);

        //---- [Level::Actor::TilePlaneRenderComponent::Images]
        std::string tileDirName;
        if (std::string(wwdPlane.properties.name) == "Background") { tileDirName = "BACK"; }
        else if (std::string(wwdPlane.properties.name) == "Action") { tileDirName = "ACTION"; }
        else if (std::string(wwdPlane.properties.name) == "Front") { tileDirName = "FRONT"; }
        else { LOG_ERROR("Unknown tile plane name: " + std::string(wwdPlane.properties.name)); }
        std::string planeImageDirPath = tileRootDirPath + "/" + tileDirName + "/*";
        XML_ADD_TEXT_ELEMENT("ImagePath", planeImageDirPath.c_str(), planeRenderComponentElem);

        //[Level::Actor::TilePlaneRenderComponent::PlaneProperties]
        TiXmlElement* planeProperties = new TiXmlElement("PlaneProperties");
        planeRenderComponentElem->LinkEndChild(planeProperties);

        XML_ADD_TEXT_ELEMENT("PlaneName", wwdPlane.properties.name, planeProperties);

        XML_ADD_TEXT_ELEMENT("MainPlane", ToStr((wwdPlane.properties.flags & WAP_PLANE_FLAG_MAIN_PLANE) != 0).c_str(), planeProperties);
        XML_ADD_TEXT_ELEMENT("NoDraw", ToStr((wwdPlane.properties.flags & WAP_PLANE_FLAG_NO_DRAW) != 0).c_str(), planeProperties);
        XML_ADD_TEXT_ELEMENT("WrappedX", ToStr((wwdPlane.properties.flags & WAP_PLANE_FLAG_X_WRAPPING) != 0).c_str(), planeProperties);
        XML_ADD_TEXT_ELEMENT("WrappedY", ToStr((wwdPlane.properties.flags & WAP_PLANE_FLAG_Y_WRAPPING) != 0).c_str(), planeProperties);
        XML_ADD_TEXT_ELEMENT("TileAutoSized", ToStr((wwdPlane.properties.flags & WAP_PLANE_FLAG_AUTO_TILE_SIZE) != 0).c_str(), planeProperties);

        XML_ADD_TEXT_ELEMENT("TotalTileCount", ToStr(wwdPlane.tilesCount).c_str(), planeProperties);

        TiXmlElement* tileSize = new TiXmlElement("TilePixelSize");
        tileSize->SetAttribute("width", wwdPlane.properties.tilePixelWidth);
        tileSize->SetAttribute("height", wwdPlane.properties.tilePixelHeight);
        planeProperties->LinkEndChild(tileSize);

        TiXmlElement* planeSize = new TiXmlElement("PlanePixelSize");
        planeSize->SetAttribute("width", wwdPlane.properties.pixelWidth);
        planeSize->SetAttribute("height", wwdPlane.properties.pixelHeight);
        planeProperties->LinkEndChild(planeSize);


        TiXmlElement* moveSpeed = new TiXmlElement("MoveSpeedPercentage");
        moveSpeed->SetAttribute("x", wwdPlane.properties.movementPercentX);
        moveSpeed->SetAttribute("y", wwdPlane.properties.movementPercentY);
        planeProperties->LinkEndChild(moveSpeed);

        XML_ADD_TEXT_ELEMENT("FillColor", ToStr(wwdPlane.properties.fillColor).c_str(), planeProperties);
        XML_ADD_TEXT_ELEMENT("ImageSetsCount", ToStr(wwdPlane.properties.imageSetsCount).c_str(), planeProperties);
        XML_ADD_TEXT_ELEMENT("ZCoord", ToStr(wwdPlane.properties.coordZ).c_str(), planeProperties);

        //[Level::Actor::TilePlaneRenderComponent::Tiles]
        TiXmlElement* tiles = new TiXmlElement("Tiles");
        planeRenderComponentElem->LinkEndChild(tiles);

        uint32 tilesCount = wwdPlane.tilesCount;
        int32* pTiles = wwdPlane.tiles;
        for (uint32 tileIdx = 0; tileIdx < tilesCount; ++tileIdx)
        {
            XML_ADD_TEXT_ELEMENT("Tile", ToStr(pTiles[tileIdx]).c_str(), tiles);
        }

        if (wwdPlane.properties.flags & WAP_PLANE_FLAG_MAIN_PLANE)
        {
            mainPlaneIdx = planeIdx;
        }
    }

    // There has to be a main plane in the game
    assert(mainPlaneIdx != -1);

    //---- [Level::Actors]
    TiXmlElement* actorsElem = new TiXmlElement("Actors");
    root->LinkEndChild(actorsElem);

    WwdObject* wwdActors = wapWwd->planes[mainPlaneIdx].objects;
    uint32 actorsCount = wapWwd->planes[mainPlaneIdx].objectsCount;

    std::string imagesRootPath = wapWwd->properties.imageSet1;
    std::replace(imagesRootPath.begin(), imagesRootPath.end(), '\\', '/');
    imagesRootPath += '/';
    imagesRootPath.insert(0, 1, '/');

    std::vector<std::string> notLoadedActorList;

    for (uint32 actorIdx = 0; actorIdx < actorsCount; actorIdx++)
    {
        WwdObject actorProperties = wwdActors[actorIdx];

        WwdObject* wwdObject = &actorProperties;
        FixupWwdObject(wwdObject, levelNumber);

        std::string name = actorProperties.name;
        std::string logic = actorProperties.logic;
        std::string imageSet = actorProperties.imageSet;
        std::string sound = actorProperties.sound;

        // Get image set of actor, e.g. /LEVEL1/IMAGES/SOLDIER/*.PID
        // TODO: This is code duplication. Fix it
        static int nextPlankRowId = 0;
        std::string tmpImagesRootPath = imagesRootPath;
        std::string tmpImageSet = wwdObject->imageSet;
        bool imageSetValid = false;

        if (tmpImageSet.find("LEVEL_") == 0)
        {
            // Remove "LEVEL_" from tmpImageSet, e.g. "LEVEL_SOLDIER" -> "SOLDIER"
            tmpImageSet.erase(0, strlen("LEVEL_"));
            tmpImagesRootPath = "/LEVEL" + ToStr(levelNumber) + "/IMAGES/";
            imageSetValid = true;
        }
        else if (tmpImageSet.find("GAME_") == 0)
        {
            // Remove "GAME_" from tmpImageSet, e.g. "GAME_TREASURE_COINS" -> "TREASURE_COINS"
            tmpImageSet.erase(0, strlen("GAME_"));
            tmpImagesRootPath = std::string("/GAME/IMAGES/");
            std::replace(tmpImageSet.begin(), tmpImageSet.end(), '_', '/');
            imageSetValid = true;

        }
        else
        {
            LOG_WARNING("Unknown actor image path: " + std::string(wwdObject->imageSet));
        }


        if (imageSetValid)
        {
            //std::replace(tmpImageSet.begin(), tmpImageSet.end(), '_', '/');
            tmpImageSet += "/*";
            tmpImageSet = tmpImagesRootPath + tmpImageSet;
        }

        if (logic == "JumpSwitch")
        {
            EnemyBrain::AddJumpSwitch(Point(wwdObject->x, wwdObject->y), Point(wwdObject->minX, wwdObject->minY));
            continue;
        }

        // Nei livelli personalizzati: immagini che non esistono, e la fila di campioni con il sacchetto
        // che gli autori tenevano in un angolo del livello
        shared_ptr<LevelData> pLevelData = g_pApp->GetGameLogic()->GetCurrentLevelData();
        if (pLevelData && pLevelData->IsCustom())
        {
            const std::string images = wwdObject->imageSet;
            if ((images == "GAME_AMMO_DEATHBAG" && logic != "AmmoPowerup") ||
                (!images.empty() && images != "NONE" && imageSetValid && g_pApp->GetResourceCache()->Match(tmpImageSet).empty()))
            {
                continue;
            }
        }

        // Le maledizioni ci sono solo nelle gare
        if (logic == "CursePowerup" && !Race::Get().HasCurses())
        {
            continue;
        }

        // Le due spade vicino a Omar le gestisce lui: devono ricomparire
        if (levelNumber == 14 && logic == "SpecialPowerup" && wwdObject->x > 39900)
        {
            continue;
        }

        TiXmlNode* pLastBefore = root->LastChild();

        // Here should be any objects that cant for some reason by created in that function
        if (logic.find("StackedCrates") != std::string::npos)
        {
            // Le casse in pila sono tante quanti gli oggetti indicati: la prima c'e' sempre, "height" non conta
            const WwdRect& r1 = wwdObject->userRect1;
            const WwdRect& r2 = wwdObject->userRect2;
            std::vector<int> items;
            items.push_back(wwdObject->powerup != 0 ? wwdObject->powerup : r1.left);
            if (wwdObject->powerup != 0 && r1.left != 0) { items.push_back(r1.left); }
            for (int item : { (int)r1.top, (int)r1.right, (int)r1.bottom, (int)r2.left, (int)r2.top, (int)r2.right, (int)r2.bottom })
            {
                if (item != 0) { items.push_back(item); }
            }

            int zCoord = wwdObject->z;
            if (zCoord == 0)
            {
                zCoord = logic == "FrontStackedCrates" ? 5000 : 1000;
            }

            static int s_NextStackId = 0;
            s_NextStackId++;
            std::string crateImageSet = "/LEVEL" + ToStr(levelNumber) + "/IMAGES/CRATES/*";
            for (int crateIdx = 0; crateIdx < (int)items.size(); crateIdx++)
            {
                root->LinkEndChild(ActorTemplates::CreateXmlData_CrateActor(
                    crateImageSet,
                    Point(wwdObject->x, wwdObject->y - crateIdx * 40),
                    { PickupType(items[crateIdx]) },
                    1, zCoord + 1 + crateIdx, s_NextStackId, wwdObject->y));
            }
        }
        else if (logic == "BreakPlank")
        {
            Point position = Point(wwdObject->x, wwdObject->y);
            ActorPrototype proto = ActorPrototype_None;

            switch (levelNumber)
            {
                case 5: proto = ActorPrototype_Level5_CrumblingPeg; break;
                case 11: proto = ActorPrototype_Level11_BreakPlank; break;
                case 12: proto = ActorPrototype_Level12_CrumblingPeg; break;
                default: notLoadedActorList.push_back(actorProperties.logic); continue;
            }

            // Temporary hack
            assert(
                proto == ActorPrototype_Level5_CrumblingPeg 
                || proto == ActorPrototype_Level11_BreakPlank
                || proto == ActorPrototype_Level12_CrumblingPeg
            );

            int crumbleDelay = wwdObject->counter;
            int width = (std::max)(1, (int)wwdObject->width);
            const int rowId = nextPlankRowId++;

            for (int pegIdx = 0; pegIdx < width; pegIdx++)
            {
                root->LinkEndChild(
                    ActorTemplates::CreateXmlData_CrumblingPeg(proto, position, tmpImageSet, crumbleDelay, rowId, pegIdx));

                position.x += 64;
            }
        }
        else if (std::string(actorProperties.logic) == "CannonSwitch")
        {
            // La leva la crea GabrielCannonComponent, che la muove a ogni sparo
        }
        else
        {
            if (TiXmlElement* pActorElem = WwdObjectToXml(&actorProperties, imagesRootPath, levelNumber))
            {
                root->LinkEndChild(pActorElem);
            }
            else
            {
                notLoadedActorList.push_back(actorProperties.logic);
            }
        }

        for (TiXmlNode* pNew = pLastBefore->NextSibling(); pNew != NULL; pNew = pNew->NextSibling())
        {
            SetZone(pNew->ToElement(), logic);
            SetDepth(pNew->ToElement(), logic, wwdObject->z);
            SetPlatform(pNew->ToElement(), logic, wwdObject->imageSet, levelNumber);
            if (logic == "BreakPlank")
            {
                pNew->ToElement()->SetAttribute("Plank", "true");
            }
        }
    }

    if (notLoadedActorList.size() > 0)
    {
        // sort | uniq
        std::sort(notLoadedActorList.begin(), notLoadedActorList.end());
        notLoadedActorList.erase(unique(notLoadedActorList.begin(), notLoadedActorList.end()), notLoadedActorList.end());

        LOG_ERROR("Failed to load certain actors:");
        for (const std::string& actorLogic : notLoadedActorList)
        {
            LOG_ERROR("NOT LOADED: " + actorLogic);
        }

        FAIL("Failed to load level " + ToStr(levelNumber) + " due to unimplemented actor prototypes");
    }

    root->LinkEndChild(CreateClawActor(wapWwd));

    // Create HUD
    root->LinkEndChild(CreateHUDElement("/GAME/IMAGES/INTERFACE/TREASURECHEST/*", 150, "/GAME/ANIS/INTERFACE/CHEST.ANI", Point(14, 15), false, false, "score"));
    root->LinkEndChild(CreateHUDElement("/GAME/IMAGES/INTERFACE/STOPWATCH/*", 125, "", Point(10, 48), false, false, "stopwatch", false));
    root->LinkEndChild(CreateHUDElement("/GAME/IMAGES/INTERFACE/HEALTHHEART/*", 125, "", Point(-31, 15), true, false, "health"));
    root->LinkEndChild(CreateHUDElement("/GAME/IMAGES/INTERFACE/WEAPONS/PISTOL/*", 0, "/GAME/ANIS/INTERFACE/PISTOL.ANI", Point(-26, 44), true, false, "pistol", true));
    root->LinkEndChild(CreateHUDElement("/GAME/IMAGES/INTERFACE/WEAPONS/MAGIC/*", 0, "/GAME/ANIS/INTERFACE/MAGIC.ANI", Point(-26, 44), true, false, "magic", false));
    root->LinkEndChild(CreateHUDElement("/GAME/IMAGES/INTERFACE/WEAPONS/DYNAMITE/*", 0, "/GAME/ANIS/INTERFACE/DYNAMITE.ANI", Point(-26, 44), true, false, "dynamite", false));
    root->LinkEndChild(CreateHUDElement("/GAME/IMAGES/INTERFACE/LIVESHEAD/*", 0, "/GAME/ANIS/INTERFACE/LIVES.ANI", Point(-18, 72), true, false, "lives"));

    // Boss Bar
    HUDElementDef def;
    def.imageSet = "/GAME/IMAGES/BOSSBAR/*";
    def.isPositionProtortional = true;
    // Come nell'originale: 33 punti sopra il fondo dello schermo
    def.positionProportion = Point(0.5, 1.0);
    def.offsetY = -33;
    def.isAnchoredRight = false;
    def.isAnchoredBottom = false;
    def.HUDElemKey = "bossbar";
    def.isVisible = false;

    root->LinkEndChild(CreateHUDElement(def));

    //xmlDoc.Print();


    //xmlDoc.SaveFile("LEVEL1.xml");
    return root;
}

void FixupWwdObject(WwdObject* pObj, int levelNumber)
{
    std::string logic = pObj->logic;
    std::string image = pObj->imageSet;
}
