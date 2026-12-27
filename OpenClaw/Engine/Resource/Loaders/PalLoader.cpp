#include "PalLoader.h"

#include "../../GameApp/BaseGameApp.h"

//=================================================================================================
// PalResourceExtraData
//
//     Colori letti da un file PAL
//

PalResourceExtraData::~PalResourceExtraData()
{
    if (_palette != NULL)
    {
        WAP_PalDestroy(_palette);
    }
}

void PalResourceExtraData::LoadPal(char* rawBuffer, uint32 size)
{
    _palette = WAP_PalLoadFromData(rawBuffer, size);
}

//=================================================================================================
// PalResourceLoader
//
//     Carica i 256 colori di un file PAL
//

bool PalResourceLoader::VLoadResource(char* rawBuffer, uint32 rawSize, std::shared_ptr<ResourceHandle> handle)
{
    if (rawSize <= 0 || rawBuffer == NULL)
    {
        LOG_ERROR("Received invalid rawBuffer or its size");
        return false;
    }

    shared_ptr<PalResourceExtraData> extraData = shared_ptr<PalResourceExtraData>(new PalResourceExtraData());
    extraData->LoadPal(rawBuffer, rawSize);

    handle->SetExtraData(extraData);

    return true;
}

// Legge i colori di un livello, NULL se non ci sono
WapPal* PalResourceLoader::LoadAndReturnPal(const char* resourceString)
{
    Resource resource(resourceString);

    shared_ptr<ResourceHandle> handle = g_pApp->GetResourceCache()->GetHandle(&resource);
    shared_ptr<PalResourceExtraData> extraData = std::static_pointer_cast<PalResourceExtraData>(handle->GetExtraData());

    if (!extraData)
    {
        LOG_ERROR("Could not cast type to PalResourceExtraData. Check if PalResourceLoader is registered.");
        return NULL;
    }

    return extraData->GetPalette();
}

std::shared_ptr<PalResourceLoader> PalResourceLoader::Create()
{
    return shared_ptr<PalResourceLoader>(new PalResourceLoader());
}