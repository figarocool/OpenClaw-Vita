#include "WavLoader.h"
#include "SoundConverter.h"

#include "../../GameApp/BaseGameApp.h"

//=================================================================================================
// class WavResourceExtraData
//
//     This class implements the IResourceExtraData
//

// Custom deallocator for SDL stuff
void DeleteMixChunk(Mix_Chunk* sound)
{
    Mix_FreeChunk(sound);
}

WavResourceExtraData::~WavResourceExtraData()
{
    // Sound takes care of its own destruction
}

void WavResourceExtraData::LoadWavSound(char* rawBuffer, uint32 size)
{
    Mix_Chunk* pChunk = SoundConverter::Convert((const uint8_t*)rawBuffer, size);
    if (pChunk == NULL)
    {
        pChunk = Mix_LoadWAV_RW(SDL_RWFromMem((void*)rawBuffer, size), 1);
    }
    _sound = shared_ptr<Mix_Chunk>(pChunk, DeleteMixChunk);
    if (_sound == NULL)
    {
        LOG_ERROR("Failed to load WAV sound");
    }
    //LOG("RawBufferSize = " + ToStr(size) + ", Sound size = " + ToStr(_sound->alen));
}

//=================================================================================================
// class WavResourceLoader
//
//     This class implements the IResourceLoader interface with WAV sound format
//

bool WavResourceLoader::VLoadResource(char* rawBuffer, uint32 rawSize, std::shared_ptr<ResourceHandle> handle)
{
    if (rawSize <= 0 || rawBuffer == NULL)
    {
        LOG_ERROR("Received invalid rawBuffer or its size");
        return false;
    }

    shared_ptr<WavResourceExtraData> extraData;
    if (m_pMeasured && m_pMeasuredBuffer == rawBuffer)
    {
        extraData.swap(m_pMeasured);
    }
    else
    {
        extraData = shared_ptr<WavResourceExtraData>(new WavResourceExtraData());
        extraData->LoadWavSound(rawBuffer, rawSize);
    }
    m_pMeasured.reset();
    m_pMeasuredBuffer = NULL;

    if (extraData->GetSound() == NULL)
    {
        LOG_ERROR("Failed to load sound. Is sound system initialized ?");
    }

    handle->SetExtraData(extraData);

    return true;
}

uint32 WavResourceLoader::VGetLoadedResourceSize(char* rawBuffer, uint32 rawSize)
{
    // Per sapere quanto occupa bisogna convertirlo, e sulla Vita e' lento: VLoadResource riusa questo
    m_pMeasured = shared_ptr<WavResourceExtraData>(new WavResourceExtraData());
    m_pMeasured->LoadWavSound(rawBuffer, rawSize);
    m_pMeasuredBuffer = rawBuffer;
    return m_pMeasured->GetSound() ? m_pMeasured->GetSound()->alen : 0;
}

shared_ptr<Mix_Chunk> WavResourceLoader::LoadAndReturnSound(const char* resourceString)
{
    Resource resource(resourceString);

    shared_ptr<ResourceHandle> handle = g_pApp->GetResourceCache()->GetHandle(&resource);
    if (!handle)
    {
        LOG_WARNING("Could not load sound: " + std::string(resourceString));
        return NULL;
    }

    shared_ptr<WavResourceExtraData> extraData = std::static_pointer_cast<WavResourceExtraData>(handle->GetExtraData());

    if (!extraData)
    {
        LOG_ERROR("Could not cast type to WavResourceExtraData. Check if WavResourceLoader is registered.");
        return NULL;
    }

    return extraData->GetSound();
}

std::shared_ptr<WavResourceLoader> WavResourceLoader::Create()
{
    return shared_ptr<WavResourceLoader>(new WavResourceLoader());
}