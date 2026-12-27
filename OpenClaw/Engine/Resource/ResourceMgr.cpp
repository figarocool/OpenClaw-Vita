#include "ResourceMgr.h"
#include "ResourceCache.h"

ResourceMgrImpl::~ResourceMgrImpl()
{

}

void ResourceMgrImpl::VAddResourceCache(std::shared_ptr<ResourceCache> &pCache)
{
    m_ResourceCacheList.push_back(pCache);
}

// L'archivio con quel nome, NULL se non c'e'
std::shared_ptr<ResourceCache> ResourceMgrImpl::VGetResourceCacheFromName(const std::string& resCacheName)
{
    assert(m_ResourceCacheList.size() > 0);

    for (auto &pResCache : m_ResourceCacheList)
    {
        if (pResCache->GetName() == resCacheName)
        {
            return pResCache;
        }
    }

    return NULL;
}

std::shared_ptr<ResourceHandle> ResourceMgrImpl::VGetHandle(Resource* r, const std::string& resCacheName)
{
    assert(!m_ResourceCacheList.empty());



    // Cerca un archivio dal nome
    if (!resCacheName.empty())
    {
        std::shared_ptr<ResourceCache> pResCache = VGetResourceCacheFromName(resCacheName);
        assert(pResCache != NULL);

        return pResCache->GetHandle(r);
    }
    else // Cerca in tutti gli archivi
    {
        for (auto &pResCache : m_ResourceCacheList)
        {
            if (std::shared_ptr<ResourceHandle> pHandle = pResCache->GetHandle(r))
            {
                return pHandle;
            }
        }
    }

    return nullptr;
}

int32 ResourceMgrImpl::VPreload(const std::string pattern, void(*progressCallback)(int32, bool &), const std::string& resCacheName)
{
    assert(!m_ResourceCacheList.empty());

    int32 totalLoaded = 0;

    // Prepara un archivio dal nome
    if (!resCacheName.empty())
    {
        std::shared_ptr<ResourceCache> pResCache = VGetResourceCacheFromName(resCacheName);
        assert(pResCache != NULL);

        return pResCache->Preload(pattern, progressCallback);
    }
    else // Prepara tutti gli archivi
    {
        for (auto &pResCache : m_ResourceCacheList)
        {
            totalLoaded += pResCache->Preload(pattern, progressCallback);
        }
    }

    return totalLoaded;
}

// I file che somigliano al modello, in un archivio o in tutti
std::vector<std::string> ResourceMgrImpl::VMatch(const std::string pattern, const std::string& resCacheName)
{
    assert(!m_ResourceCacheList.empty());

    std::vector<std::string> matchedStrings;

    if (!resCacheName.empty())
    {
        std::shared_ptr<ResourceCache> pResCache = VGetResourceCacheFromName(resCacheName);
        assert(pResCache != NULL);

        matchedStrings = pResCache->Match(pattern);
    }
    else
    {
        for (auto &pResCache : m_ResourceCacheList)
        {
            std::vector<std::string> matched = pResCache->Match(pattern);
            matchedStrings.insert(matchedStrings.end(), matched.begin(), matched.end());
        }
    }

    return matchedStrings;
}

// I file di una cartella, in un archivio o in tutti
std::vector<std::string> ResourceMgrImpl::VGetAllFilesInDirectory(const char* directoryPath, const std::string& resCacheName)
{
    assert(!m_ResourceCacheList.empty());

    std::vector<std::string> allFiles;

    if (!resCacheName.empty())
    {
        std::shared_ptr<ResourceCache> pResCache = VGetResourceCacheFromName(resCacheName);
        assert(pResCache != NULL);

        allFiles = pResCache->GetAllFilesInDirectory(directoryPath);
    }
    else
    {
        for (auto &pResCache : m_ResourceCacheList)
        {
            std::vector<std::string> files = pResCache->GetAllFilesInDirectory(directoryPath);
            allFiles.insert(allFiles.end(), files.begin(), files.end());
        }
    }

    return allFiles;
}

// Svuota la memoria, di un archivio o di tutti
void ResourceMgrImpl::VFlush(const std::string& resCacheName)
{
    assert(!m_ResourceCacheList.empty());

    std::vector<std::string> allFiles;

    if (!resCacheName.empty())
    {
        std::shared_ptr<ResourceCache> pResCache = VGetResourceCacheFromName(resCacheName);
        assert(pResCache != NULL);

        pResCache->Flush();
    }
    else
    {
        for (auto &pResCache : m_ResourceCacheList)
        {
            pResCache->Flush();
        }
    }
}

// Vero se c'e' un archivio con quel nome
bool ResourceMgrImpl::VHasResourceCache(const std::string& resCacheName)
{
    bool bHasResCache = false;
    for (auto &pResCache : m_ResourceCacheList)
    {
        if (pResCache->GetName() == resCacheName)
        {
            return true;
        }
    }

    return bHasResCache;
}