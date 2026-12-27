#ifndef RESOURCECACHE_H_
#define RESOURCECACHE_H_

#include <list>
#include <map>
#include <vector>

#include <stdlib.h>
#include <libwap.h>
#include "../SharedDefines.h"
#include "ZipFile.h"

// Il nome di un file dentro gli archivi
class Resource
{
public:
    Resource(const std::string &name);

    inline std::string GetName() { return _name; }

protected:
    std::string _name;
};

//-------------------------------------------------------------------------------------------------
// Interfacce
//-------------------------------------------------------------------------------------------------

class IResourceExtraData
{
public:
    virtual std::string VToString() = 0;
};

// Comodo per non ripetere codice, ma non tutte le risorse
// si caricano con un semplice LoadAndReturn
/*template <typename T>
class IResourceExtraData
{
public:
    virtual std::string VToString() = 0;
    T* GetExtraData() { return _extraData; }
    static T* LoadAndReturnExtraData(const char* resourceString)
    {
        Resource resource(resourceString);

        std::shared_ptr<ResourceHandle> handle = g_pApp->GetResourceCache()->GetHandle(&resource));
        std::shared_ptr<T> extraData = std::static_pointer_cast<T>(handle->GetExtraData());

        if (!extraData)
        {
            LOG_ERROR("Could not cast type to: " + VToString() + ". Check if proper resource loader is registered.");
            return NULL;
        }

        return extraData->GetExtraData();
    }

protected:
    T* _extraData;
};*/

class IResourceFile
{
public:
    virtual bool VOpen() = 0;
    virtual std::string VGetName() const = 0;
    virtual int32 VGetRawResourceSize(Resource* r) = 0;
    virtual int32 VGetRawResource(Resource* r, char* outBuffer) = 0;
    virtual int32 VGetNumResources() const = 0;
    virtual std::string VGetResourceName(int32 num) const = 0;
    virtual bool VIsUsingDevelopmentDIrectories() const = 0;
    virtual std::vector<std::string> GetAllFilesInDirectory(const char* directoryPath) = 0;
    virtual ~IResourceFile() { }
};

class ResourceHandle;
// Legge un tipo di file e lo prepara per il gioco
class IResourceLoader
{
public:
    virtual std::string VGetPattern() = 0;
    virtual bool VUseRawFile() = 0;
    virtual bool VDiscardRawBufferAfterLoad() = 0;
    virtual bool VAddNullZero() { return false; }
    // Vero se quello che serve finisce tutto negli ExtraData: una seconda copia sarebbe memoria sprecata
    virtual bool VKeepsOnlyExtraData() { return false; }
    virtual uint32 VGetLoadedResourceSize(char* rawBuffer, uint32 rawSize) = 0;
    virtual bool VLoadResource(char* buffer, uint32 rawSize, std::shared_ptr<ResourceHandle> handle) = 0;
};

//-------------------------------------------------------------------------------------------------

class ResourceRezArchive : public IResourceFile
{
public:
    ResourceRezArchive(const std::string rezArchiveFileName);
    virtual ~ResourceRezArchive();

    // Funzioni pubbliche
    virtual bool VOpen();
    virtual std::string VGetName() const { return _rezArchiveFileName; }
    virtual int32 VGetRawResourceSize(Resource* r);
    virtual int32 VGetRawResource(Resource* r, char* outBuffer);
    virtual int32 VGetNumResources() const;
    virtual std::string VGetResourceName(int32 num) const;
    virtual bool VIsUsingDevelopmentDIrectories() const { return false; }
    virtual std::vector<std::string> GetAllFilesInDirectory(const char* directoryPath);

private:
    RezArchive* _rezArchive;
    std::string _rezArchiveFileName;
};

// I file del nostro archivio ASSETS.ZIP
class ResourceZipArchive : public IResourceFile
{
public:
    ResourceZipArchive(const std::string resFileName) { m_pZipFile = NULL; m_FileName = resFileName; }
    virtual ~ResourceZipArchive();

    virtual bool VOpen();
    virtual std::string VGetName() const { return m_FileName; }
    virtual int VGetRawResourceSize(Resource* r);
    virtual int VGetRawResource(Resource* r, char *buffer);
    virtual int VGetNumResources() const;
    virtual std::string VGetResourceName(int num) const;
    virtual bool VIsUsingDevelopmentDIrectories() const { return false; }
    virtual std::vector<std::string> GetAllFilesInDirectory(const char* directoryPath);

private:
    ZipFile *m_pZipFile;
    std::string m_FileName;
};

//------------------------------------------------------------------------------------------------

class ResourceCache;
// Una risorsa in memoria. Si libera quando nessuno la usa piu'
class ResourceHandle
{
public:
    ResourceHandle(Resource& resource, char* buffer, uint32 size, ResourceCache* resCache);
    virtual ~ResourceHandle();

    const std::string GetName() { return _resource.GetName(); }
    uint32 GetSize() const { return _size; }
    char* GetDataBuffer() const { return _buffer; }
    char* GetWritableBuffer() { return _buffer; }

    std::shared_ptr<IResourceExtraData> GetExtraData() { return _extraData; }
    void SetExtraData(std::shared_ptr<IResourceExtraData> extraData) { _extraData = extraData; }

protected:
    Resource _resource;
    char* _buffer;
    uint32 _size;
    std::shared_ptr<IResourceExtraData> _extraData;
    ResourceCache* _resourceCache;

private:
    friend class ResourceCache;
    bool m_bInCache = false;                                            // Falso se la cache l'ha gia' scartata
    std::list<std::shared_ptr<ResourceHandle>>::iterator m_Place;       // Dove sta nella lista della cache
};

typedef std::list<std::shared_ptr<ResourceHandle>> ResourceHandleList;
typedef std::list<std::shared_ptr<IResourceLoader>> ResourceLoaderList;
typedef std::map<std::string, ResourceHandleList::iterator> ResourceHandleMap;

// Tiene in memoria i file gia' letti. Quando non c'e' posto toglie i meno usati
class ResourceCache
{
public:
    ResourceCache(const uint32 sizeInMb, IResourceFile* resourceFile, std::string name = "");
    virtual ~ResourceCache();

    bool Init();

    std::string GetName() { return m_Name; }

    void RegisterLoader(std::shared_ptr<IResourceLoader> loader);

    std::shared_ptr<ResourceHandle> GetHandle(Resource* r);
    // Come GetHandle per chi ce l'aveva gia', senza cercarlo per nome. Vuoto se nel frattempo e' stato scartato
    std::shared_ptr<ResourceHandle> Reuse(const std::weak_ptr<ResourceHandle>& known);

    int32 Preload(const std::string pattern, void(*progressCallback)(int32, bool &));
    std::vector<std::string> Match(const std::string pattern);
    std::vector<std::string> GetAllFilesInDirectory(const char* directoryPath);

    void Flush();
    // Butta via quello che serve a un solo livello e tiene suoni e immagini di Claw e del gioco,
    // altrimenti verrebbero riletti dalla scheda in piena partita
    void FlushLevel();
    uint64 GetAllocatedSize() const { return _allocated; }

    bool IsUsingDevelopmentDirectories() { assert(_resourceFile != NULL); return _resourceFile->VIsUsingDevelopmentDIrectories(); }

    void MemoryHasBeenFreed(uint32 size);

protected:
    bool MakeRoom(uint32 size);
    char* Allocate(uint32 size, bool bOnlyCount = false);
    void Free(std::shared_ptr<ResourceHandle> gonner);

    std::shared_ptr<ResourceHandle> Load(Resource* r);
    std::shared_ptr<ResourceHandle> Find(Resource* r);
    void Update(std::shared_ptr<ResourceHandle> handle);

    void FreeOneResource();

private:
    std::string m_Name;
    IResourceFile* _resourceFile;

    uint64 _cacheSize;
    uint64 _allocated;

    ResourceHandleList _lruList;
    ResourceLoaderList _resourceLoaderList;
    ResourceHandleMap _resourceMap;
    std::vector<std::string> m_LowerNames;                            // Tutti i nomi dell'archivio
    std::vector<int32> m_SortedNames;                                 // Le loro posizioni, in ordine alfabetico
    std::map<std::string, std::vector<std::string>> m_MatchedNames;   // Ricerche gia' fatte
};

#endif