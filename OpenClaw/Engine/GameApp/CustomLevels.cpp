#include "CustomLevels.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <dirent.h>

#include "BaseGameApp.h"
#include "GameSaves.h"
#include "../Events/EventMgr.h"
#include "../Events/Events.h"

namespace CustomLevels
{
    static const size_t HEADER_SIZE = 1524;

    static std::string ToUpper(std::string text)
    {
        std::transform(text.begin(), text.end(), text.begin(), ::toupper);
        return text;
    }

    // La cartella puo' essere scritta in maiuscolo o in minuscolo
    static std::string GetFolder()
    {
        const std::string root = g_pApp->GetGameConfig()->assetsFolder;
        for (const char* pName : { "CUSTOM", "custom", "Custom" })
        {
            if (DIR* pDir = opendir((root + pName).c_str()))
            {
                closedir(pDir);
                return root + pName + "/";
            }
        }
        return "";
    }

    static std::string ReadText(const char* pText, size_t size)
    {
        return std::string(pText, strnlen(pText, size));
    }

    static bool ReadInfo(const std::string& path, Info& info)
    {
        FILE* pFile = fopen(path.c_str(), "rb");
        if (pFile == NULL)
        {
            return false;
        }
        std::vector<char> header(HEADER_SIZE);
        const bool bRead = fread(header.data(), 1, HEADER_SIZE, pFile) == HEADER_SIZE;
        fclose(pFile);
        uint32 signature = 0;
        memcpy(&signature, header.data(), 4);
        if (!bRead || signature != HEADER_SIZE)
        {
            return false;
        }

        info.path = path;
        info.title = ReadText(&header[16], 64);
        info.author = ReadText(&header[80], 64);
        info.created = ReadText(&header[144], 64);
        memcpy(&info.checksum, &header[748], 4);

        // Il livello base e' il numero nella cartella dei mattoni: \LEVEL1\TILES
        const std::string tiles = ToUpper(ReadText(&header[464], 128));
        const size_t pos = tiles.find("LEVEL");
        info.baseLevel = pos != std::string::npos ? atoi(tiles.c_str() + pos + 5) : 0;
        return info.baseLevel >= 1 && info.baseLevel <= (int)LEVELS_COUNT;
    }

    std::vector<Info> GetAll()
    {
        std::vector<Info> levels;
        const std::string folder = GetFolder();
        DIR* pDir = folder.empty() ? NULL : opendir(folder.c_str());
        if (pDir == NULL)
        {
            return levels;
        }
        while (dirent* pEntry = readdir(pDir))
        {
            const std::string file = pEntry->d_name;
            if (file.size() <= 4 || ToUpper(file.substr(file.size() - 4)) != ".WWD")
            {
                continue;
            }
            Info info;
            info.name = ToUpper(file.substr(0, file.size() - 4));
            if (ReadInfo(folder + file, info))
            {
                levels.push_back(info);
            }
        }
        closedir(pDir);
        std::sort(levels.begin(), levels.end(), [](const Info& a, const Info& b) { return a.name < b.name; });
        return levels;
    }

    bool Find(const std::string& name, Info& info)
    {
        for (const Info& level : GetAll())
        {
            if (level.name == ToUpper(name))
            {
                info = level;
                return true;
            }
        }
        return false;
    }

    WapWwd* Load(const std::string& path)
    {
        Info info;
        if (!ReadInfo(path, info))
        {
            return NULL;
        }
        FILE* pFile = fopen(path.c_str(), "rb");
        if (pFile == NULL)
        {
            return NULL;
        }
        fseek(pFile, 0, SEEK_END);
        std::vector<char> data(ftell(pFile));
        fseek(pFile, 0, SEEK_SET);
        const bool bRead = fread(data.data(), 1, data.size(), pFile) == data.size();
        fclose(pFile);
        return bRead ? WAP_WwdLoadFromData(data.data(), data.size()) : NULL;
    }

    void Start(const Info& info)
    {
        IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Menu_LoadGame(info.baseLevel, true, 0, info.path)));
    }
}
