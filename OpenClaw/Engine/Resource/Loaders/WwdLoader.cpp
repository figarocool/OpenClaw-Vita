#include "WwdLoader.h"

#include "../../GameApp/BaseGameApp.h"
//#include "../../Converters.h"
#include "../../Interfaces.h"

//=================================================================================================
// WwdResourceExtraData
//
//     Livello letto da un file WWD
//
//=================================================================================================

WwdResourceExtraData::~WwdResourceExtraData()
{
    if (_wapWorldLevel != NULL)
    {
        WAP_WwdDestroy(_wapWorldLevel);
    }
}

void WwdResourceExtraData::LoadWwd(char* rawBuffer, uint32 size)
{
    _wapWorldLevel = WAP_WwdLoadFromData(rawBuffer, size);
}

// Libera il livello
void WwdResourceExtraData::ReleaseWwd()
{
    if (_wapWorldLevel != NULL)
    {
        WAP_WwdDestroy(_wapWorldLevel);
        _wapWorldLevel = NULL;
    }
}

//=================================================================================================
// WwdResourceLoader
//
//     Carica i livelli in formato WWD
//
//=================================================================================================

bool WwdResourceLoader::VLoadResource(char* rawBuffer, uint32 rawSize, std::shared_ptr<ResourceHandle> handle)
{
    if (rawSize <= 0 || rawBuffer == NULL)
    {
        LOG_ERROR("Received invalid rawBuffer or its size");
        return false;
    }

    shared_ptr<WwdResourceExtraData> extraData = shared_ptr<WwdResourceExtraData>(new WwdResourceExtraData());
    extraData->LoadWwd(rawBuffer, rawSize);

    handle->SetExtraData(extraData);

    return true;
}

WapWwd* WwdResourceLoader::LoadAndReturnWwd(const char* resourceString)
{
    Resource resource(resourceString);

    shared_ptr<ResourceHandle> wwdHandle = g_pApp->GetResourceCache()->GetHandle(&resource);
    shared_ptr<WwdResourceExtraData> extraData = std::static_pointer_cast<WwdResourceExtraData>(wwdHandle->GetExtraData());

    if (!extraData)
    {
        LOG_ERROR("Could not cast type to WwdResourceExtraData. Check if WwdResourceLoader is registered.");
        return NULL;
    }

    // Il livello puo' essere stato liberato dopo un caricamento (vedi ReleaseCachedWwd):
    // i dati grezzi ci sono ancora, quindi si rilegge.
    if (extraData->GetWwd() == NULL)
    {
        extraData->LoadWwd(wwdHandle->GetDataBuffer(), wwdHandle->GetSize());
    }

    return extraData->GetWwd();
}

// Libera il livello: dopo averlo caricato non serve piu'
void WwdResourceLoader::ReleaseCachedWwd(const char* resourceString)
{
    Resource resource(resourceString);

    shared_ptr<ResourceHandle> wwdHandle = g_pApp->GetResourceCache()->GetHandle(&resource);
    shared_ptr<WwdResourceExtraData> extraData = std::static_pointer_cast<WwdResourceExtraData>(wwdHandle->GetExtraData());

    if (extraData)
    {
        extraData->ReleaseWwd();
    }
}

std::shared_ptr<WwdResourceLoader> WwdResourceLoader::Create()
{
    return shared_ptr<WwdResourceLoader>(new WwdResourceLoader());
}