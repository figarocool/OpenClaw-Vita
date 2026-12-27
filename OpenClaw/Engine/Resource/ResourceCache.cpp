#include <algorithm>
#include <cctype>

#include <libwap.h>

#include "ResourceCache.h"
#include "../Util/StringUtil.h"
#include "../Util/SpeedLog.h"

//
// Resource::Resource
//
Resource::Resource(const std::string& name)
{
    _name = name;
    // Porta il nome in minuscolo
    std::transform(_name.begin(), _name.end(), _name.begin(), (int(*)(int)) std::tolower);
}

//=================================================================================================
// ResourceRezArchive
//
//     Legge le risorse da un archivio REZ
//

ResourceRezArchive::ResourceRezArchive(const std::string rezArchiveFileName)
{
    _rezArchiveFileName = rezArchiveFileName;
    _rezArchive = NULL;
}

ResourceRezArchive::~ResourceRezArchive()
{
    // Questo puntatore e' di libwap
    if (_rezArchive)
    {
        WAP_DestroyRezArchive(_rezArchive);
    }
}

// Apre l'archivio REZ, falso se non riesce
bool ResourceRezArchive::VOpen()
{
    _rezArchive = WAP_LoadRezArchive(_rezArchiveFileName.c_str());
    if (_rezArchive == NULL)
    {
        LOG_ERROR("Could not load Rez archive: " + _rezArchiveFileName);
        return false;
    }
    
    return true;
}

// Grandezza di un file dell'archivio
int32 ResourceRezArchive::VGetRawResourceSize(Resource* r)
{
    RezFile* rezFile = WAP_GetRezFileFromRezArchive(_rezArchive, r->GetName().c_str());
    if (rezFile == NULL)
    {
        LOG_ERROR("Could not locate: " + r->GetName() + " in rezArchive: " + _rezArchiveFileName);
        return -1;
    }

    return rezFile->size;
}

// outBuffer deve essere memoria valida
int32 ResourceRezArchive::VGetRawResource(Resource* r, char* outBuffer)
{
    assert(outBuffer != NULL);

    RezFile* rezFile = WAP_GetRezFileFromRezArchive(_rezArchive, r->GetName().c_str());
    if (rezFile == NULL)
    {
        LOG_ERROR("Could not locate: " + r->GetName() + " in rezArchive: " + _rezArchiveFileName);
        return -1;
    }

    // Questa memoria e' di libwap, quindi se ne fa una copia
    char* data = WAP_GetRezFileData(rezFile);
    //LOG_WARNING("rezFile->fullName = " + std::string(rezFile->fullPathAndName));
    if (data == NULL)
    {
        LOG_ERROR("Could not load buffer for rez file: " + r->GetName() + " in rezArchive: " + _rezArchiveFileName);
        return -1;
    }

    // 
    memcpy(outBuffer, data, rezFile->size);

    // I dati di libwap non servono piu'
    WAP_FreeFileData(rezFile);

    return rezFile->size;
}

int32 ResourceRezArchive::VGetNumResources() const
{
    return WAP_GetRezFilesCount(_rezArchive);
}

// Nome di un file, dato il suo numero
std::string ResourceRezArchive::VGetResourceName(int32 num) const
{
    RezFile* rezFile = WAP_GetRezFileFromFileIdx(_rezArchive, num);
    if (rezFile == NULL)
    {
        return "NOT_FOUND";
    }

    return rezFile->fullPathAndName;
}

// I file che stanno in una cartella dell'archivio
std::vector<std::string> ResourceRezArchive::GetAllFilesInDirectory(const char* directoryPath)
{
    std::vector<std::string> filesInDirectory;

    RezDirectory* rezDirectory = WAP_GetRezDirectoryFromRezArchive(_rezArchive, directoryPath);
    if (rezDirectory == NULL || rezDirectory->directoryContents == NULL)
    {
        return filesInDirectory;
    }
    
    RezDirectoryContents* pDirectoryContents = rezDirectory->directoryContents;
    uint32 filesCount = pDirectoryContents->rezFilesCount;
    for (uint32 fileIdx = 0; fileIdx < filesCount; ++fileIdx)
    {
        filesInDirectory.push_back(pDirectoryContents->rezFiles[fileIdx]->fullPathAndName);
    }

    return filesInDirectory;
}

//=================================================================================================
// ResourceZipArchive
//
//     Legge le risorse da un file ZIP
//

ResourceZipArchive::~ResourceZipArchive()
{
    SAFE_DELETE(m_pZipFile);
}

// Apre l'archivio ZIP
bool ResourceZipArchive::VOpen()
{
    m_pZipFile = new ZipFile;
    if (m_pZipFile)
    {
        return m_pZipFile->Init(m_FileName.c_str());
    }
    return false;
}

// Grandezza di un file dello ZIP, -1 se non c'e'
int ResourceZipArchive::VGetRawResourceSize(Resource* r)
{
    std::string path = r->GetName().c_str();
    int resourceNum = m_pZipFile->Find(path);
    if (resourceNum == -1)
    {
        return -1;
    }

    return m_pZipFile->GetFileLen(resourceNum);
}

// Legge un file dallo ZIP
int ResourceZipArchive::VGetRawResource(Resource* r, char *buffer)
{
    int size = 0;
    std::string path = r->GetName();
    int resourceNum = m_pZipFile->Find(path);
    size = m_pZipFile->GetFileLen(resourceNum);
    if (size >= 0)
    {
        m_pZipFile->ReadFile(resourceNum, buffer);
    }

    return size;
}

int ResourceZipArchive::VGetNumResources() const
{
    return (m_pZipFile == NULL) ? 0 : m_pZipFile->GetNumFiles();
}

// Nome di un file, vuoto se il numero e' sbagliato
std::string ResourceZipArchive::VGetResourceName(int num) const
{
    std::string resName = "";
    if (m_pZipFile != NULL && num >= 0 && num < m_pZipFile->GetNumFiles())
    {
        resName = m_pZipFile->GetFilename(num);
    }
    return resName;
}

std::vector<std::string> ResourceZipArchive::GetAllFilesInDirectory(const char* directoryPath)
{
    std::vector<std::string> filesInDirectory;

    std::string dirPath = directoryPath;
    // Le nostre cartelle cominciano e finiscono con "/"
    if (dirPath.size() > 0 && dirPath[0] != '/')
    {
        dirPath.insert(0, "/");
    }
    if (dirPath.back() != '/')
    {
        dirPath += "/";
    }
    auto findIt = m_pZipFile->m_DirToFileListMap.find(dirPath);
    if (findIt != m_pZipFile->m_DirToFileListMap.end())
    {
        filesInDirectory.insert(filesInDirectory.end(), findIt->second.begin(), findIt->second.end());
    }

    return filesInDirectory;
}

//=================================================================================================
// ResourceHandle
//

ResourceHandle::ResourceHandle(Resource& resource, char* buffer, uint32 size, ResourceCache* resCache)
    : _resource(resource)
{
    _buffer = buffer;
    _size = size;
    _extraData = NULL;
    _resourceCache = resCache;
}

ResourceHandle::~ResourceHandle()
{
    SAFE_DELETE_ARRAY(_buffer);

    _resourceCache->MemoryHasBeenFreed(_size);
}

//=================================================================================================
// ResourceCache
//

ResourceCache::ResourceCache(const uint32 sizeInMB, IResourceFile* resourceFile, std::string name)
{
    m_Name = name;
    _cacheSize = sizeInMB * 1024 * 1024;
    _allocated = 0;
    _resourceFile = resourceFile;
}

// Libera tutto
ResourceCache::~ResourceCache()
{
    while (!_lruList.empty())
    {
        FreeOneResource();
    }

    SAFE_DELETE(_resourceFile);
}

// Apre l'archivio, falso se non riesce
bool ResourceCache::Init()
{
    if (_resourceFile->VOpen())
    {
        return true;
    }

    return false;
}

void ResourceCache::RegisterLoader(std::shared_ptr<IResourceLoader> loader)
{
    _resourceLoaderList.push_front(loader);
}

// Prende una risorsa dalla memoria, o la legge se non c'e'
std::shared_ptr<ResourceHandle> ResourceCache::GetHandle(Resource* r)
{
    std::shared_ptr<ResourceHandle> handle(Find(r));
    if (handle == nullptr)
    {
        handle = Load(r);
    }
    else
    {
        Update(handle);
    }

    return handle;
}

// Riusa una risorsa senza cercarla per nome, se e' ancora in memoria
std::shared_ptr<ResourceHandle> ResourceCache::Reuse(const std::weak_ptr<ResourceHandle>& known)
{
    std::shared_ptr<ResourceHandle> handle = known.lock();
    if (handle && handle->m_bInCache)
    {
        Update(handle);
        return handle;
    }
    return nullptr;
}

std::shared_ptr<ResourceHandle> ResourceCache::Load(Resource* r)
{
    SpeedLog::WorkTimer timer(SpeedLog::Work_File, r->GetName().c_str());
    std::shared_ptr<IResourceLoader> loader;
    std::shared_ptr<ResourceHandle> handle;

    for (auto resourceLoader : _resourceLoaderList)
    {
        std::shared_ptr<IResourceLoader> testLoader = resourceLoader;

        if (WildcardMatch(testLoader->VGetPattern().c_str(), r->GetName().c_str()))
        {
            loader = testLoader;
            break;
        }
    }

    if (!loader)
    {
        LOG_ERROR("Default resource loader for resource: " + r->GetName() + " not found");
        return nullptr;
    }

    int32 rawSize = _resourceFile->VGetRawResourceSize(r);
    if (rawSize < 0)
    {
        LOG_ERROR("Resource size return -1 => Resource not found. Resource: " + r->GetName());
        return nullptr;
    }

    int32 allocSize = rawSize + ((loader->VAddNullZero()) ? (1) : (0));
    char* rawBuffer = loader->VUseRawFile() ? Allocate(allocSize) : new /*(std::nothrow)*/ char[allocSize];
    if (rawBuffer == NULL)
    {
        LOG_ERROR("Could not allocate enough memory for resource: " + r->GetName() + 
            " in resource file: " + _resourceFile->VGetName());
        return nullptr;
    }
    memset(rawBuffer, 0, allocSize);

    if (_resourceFile->VGetRawResource(r, rawBuffer) < 0)
    {
        LOG_ERROR("Could not retrieve data buffer from resource: " + r->GetName() + 
            " in resource file: " + _resourceFile->VGetName());
        return nullptr;
    }

    char* buffer = NULL;
    uint32 size = 0;

    // Tiene solo i dati grezzi e la loro lunghezza
    if (loader->VUseRawFile())
    {
        buffer = rawBuffer;
        handle = std::shared_ptr<ResourceHandle>(new ResourceHandle(*r, buffer, rawSize, this));
    }
    else // Oppure il contenuto gia' letto
    {
        size = loader->VGetLoadedResourceSize(rawBuffer, rawSize);
        const bool bOnlyCount = loader->VKeepsOnlyExtraData();
        buffer = Allocate(size, bOnlyCount);
        if (buffer == NULL && !bOnlyCount)
        {
            LOG_ERROR("Could not allocate enough memory for resource: " + r->GetName() +
                " in resource file: " + _resourceFile->VGetName());
            return shared_ptr<ResourceHandle>();
        }
         
        handle = std::shared_ptr<ResourceHandle>(new ResourceHandle(*r, buffer, size, this));
        bool success = loader->VLoadResource(rawBuffer, rawSize, handle);

        if (loader->VDiscardRawBufferAfterLoad())
        {
            SAFE_DELETE_ARRAY(rawBuffer);
        }

        if (!success)
        {
            LOG_ERROR("Could not load resource: " + r->GetName() + " from raw data");
            return nullptr;
        }
    }

    if (!handle)
    {
        LOG_ERROR("Could not load any handle from resource: " + r->GetName() +
            " in resource file: " + _resourceFile->VGetName());
        return nullptr;
    }

    _lruList.push_front(handle);
    _resourceMap[r->GetName()] = _lruList.begin();
    handle->m_Place = _lruList.begin();
    handle->m_bInCache = true;

    return handle;
}

std::shared_ptr<ResourceHandle> ResourceCache::Find(Resource* r)
{
    auto found = _resourceMap.find(r->GetName());
    return found != _resourceMap.end() ? *found->second : nullptr;
}

void ResourceCache::Update(std::shared_ptr<ResourceHandle> handle)
{
    // Va in cima alla lista senza cercarla: sa gia' il suo posto
    _lruList.splice(_lruList.begin(), _lruList, handle->m_Place);
}

char* ResourceCache::Allocate(uint32 size, bool bOnlyCount)
{
    if (!MakeRoom(size))
    {
        LOG_WARNING("Out of memory in resource cache");
        return NULL;
    }

    char* mem = bOnlyCount ? NULL : new /*(std::nothrow)*/ char[size];
    if (mem || bOnlyCount)
    {
        _allocated += size;
    }

    return mem;
}

void ResourceCache::FreeOneResource()
{
    //LOG("FreeOneResource");
    ResourceHandleList::iterator gonner = _lruList.end();
    gonner--;

    shared_ptr<ResourceHandle> handle = *gonner;

    _lruList.pop_back();
    handle->m_bInCache = false;
    _resourceMap.erase(handle->GetName());
}

// Svuota la memoria
void ResourceCache::Flush()
{
    while (!_lruList.empty())
    {
        std::shared_ptr<ResourceHandle> handle = *(_lruList.begin());
        Free(handle);
    }
}

void ResourceCache::FlushLevel()
{
    for (auto it = _lruList.begin(); it != _lruList.end();)
    {
        const std::string name = (*it)->GetName();
        const bool bShared = name.find("/claw/") == 0 || name.find("/game/") == 0;
        const std::string type = name.size() > 4 ? name.substr(name.size() - 4) : "";
        if (bShared && (type == ".wav" || type == ".ani" || type == ".pid"))
        {
            if (type == ".pid")
            {
                // I colori cambiano da un livello all'altro: l'immagine si rifa' dal file, che resta in memoria
                (*it)->SetExtraData(nullptr);
            }
            ++it;
        }
        else
        {
            _resourceMap.erase(name);
            (*it)->m_bInCache = false;
            it = _lruList.erase(it);
        }
    }
}

bool ResourceCache::MakeRoom(uint32 size)
{
    if (size > _cacheSize)
    {
        return false;
    }

    int64 x = _cacheSize - _allocated;
    //LOG("Room left: " + ToStr(x));

    // NULL se non c'e' abbastanza memoria
    while (size > (_cacheSize - _allocated))
    {
        if (_lruList.empty())
        {
            return false;
        }

        FreeOneResource();
    }

    return true;
}

// Toglie una risorsa dalla memoria
void ResourceCache::Free(std::shared_ptr<ResourceHandle> gonner)
{
    auto found = _resourceMap.find(gonner->GetName());
    if (found != _resourceMap.end())
    {
        gonner->m_bInCache = false;
        _lruList.erase(found->second);
        _resourceMap.erase(found);
    }
}

void ResourceCache::MemoryHasBeenFreed(uint32 size)
{
    _allocated -= size;
}

std::vector<std::string> ResourceCache::Match(const std::string pattern)
{
    std::vector<std::string> matchingNames;

    if (_resourceFile == NULL)
    {
        return matchingNames;
    }

    // E' tutto in minuscolo, quindi si fa lo stesso anche qui
    std::string patternCopy = pattern;
    std::transform(patternCopy.begin(), patternCopy.end(), patternCopy.begin(), (int(*)(int)) std::tolower);

    // I nomi nell'archivio non cambiano: la stessa ricerca, fatta da ogni personaggio, da' sempre lo stesso elenco
    auto found = m_MatchedNames.find(patternCopy);
    if (found != m_MatchedNames.end())
    {
        return found->second;
    }

    // I nomi in minuscolo si preparano una volta sola: rifarlo a ogni ricerca durava 40 millesimi sulla Vita
    if (m_LowerNames.empty())
    {
        const int32 numFiles = _resourceFile->VGetNumResources();
        m_LowerNames.reserve(numFiles);
        for (int32 fileIdx = 0; fileIdx < numFiles; ++fileIdx)
        {
            std::string name = _resourceFile->VGetResourceName(fileIdx);
            std::transform(name.begin(), name.end(), name.begin(), (int(*)(int)) std::tolower);
            m_LowerNames.push_back(name);
            m_SortedNames.push_back(fileIdx);
        }
        std::sort(m_SortedNames.begin(), m_SortedNames.end(), [this](int32 a, int32 b) { return m_LowerNames[a] < m_LowerNames[b]; });
    }

    // In ordine alfabetico i nomi con lo stesso inizio (fino al primo carattere jolly) stanno vicini: si guardano
    // solo quelli. Guardarli tutti costava 9 millesimi alla Vita, uno scatto a ogni nuovo effetto
    const size_t start = (std::min)(patternCopy.find_first_of("*?"), patternCopy.size());
    const std::string prefix = patternCopy.substr(0, start);
    auto candidate = std::lower_bound(m_SortedNames.begin(), m_SortedNames.end(), prefix,
        [this](int32 index, const std::string& text) { return m_LowerNames[index] < text; });
    std::vector<int32> matches;
    for (; candidate != m_SortedNames.end() && m_LowerNames[*candidate].compare(0, start, prefix) == 0; ++candidate)
    {
        if (WildcardMatch(patternCopy.c_str(), m_LowerNames[*candidate].c_str()))
        {
            matches.push_back(*candidate);
        }
    }

    // L'elenco resta nell'ordine dell'archivio
    std::sort(matches.begin(), matches.end());
    for (int32 index : matches)
    {
        matchingNames.push_back(m_LowerNames[index]);
    }

    m_MatchedNames[patternCopy] = matchingNames;
    return matchingNames;
}
using namespace std;
int32 ResourceCache::Preload(const std::string pattern, void(*progressCallback)(int32, bool &))
{
    if (_resourceFile == NULL)
    {
        return 0;
    }
        
    int32 numFiles = _resourceFile->VGetNumResources();
    int32 loaded = 0;
    bool cancel = false;

    // E' tutto in minuscolo, quindi si fa lo stesso anche qui
    std::string patternCopy = pattern;
    std::transform(patternCopy.begin(), patternCopy.end(), patternCopy.begin(), (int(*)(int)) std::tolower);

    for (int32 fileIdx = 0; fileIdx < numFiles; ++fileIdx)
    {
        Resource resource(_resourceFile->VGetResourceName(fileIdx));
        //cout << "Checking pattern for resource: " << resource.GetName() << endl;

        if (WildcardMatch(patternCopy.c_str(), resource.GetName().c_str()))
        {
            // Carica quelle che mancano e salta le altre
            GetHandle(&resource);
            ++loaded;
        }

        if (progressCallback != NULL)
        {
            progressCallback((fileIdx / numFiles) * 100, cancel);
        }
    }

    return loaded;
}

std::vector<std::string> ResourceCache::GetAllFilesInDirectory(const char* directoryPath)
{
    return _resourceFile->GetAllFilesInDirectory(directoryPath);
}