#include "ResourceCorrection.h"

void OnPidLoaded(const char* resource, WapPid* pPid)
{
    const std::string resourceName(resource);

    if (resourceName == "/level2/images/towercannonleft/frame002.pid" ||
        resourceName == "/level2/images/towercannonleft/frame004.pid" ||
        resourceName == "/level2/images/towercannonleft/frame005.pid")
    {
        pPid->offsetX -= 2;
    }
    else if (resourceName == "/level2/images/towercannonright/frame002.pid" ||
             resourceName == "/level2/images/towercannonright/frame004.pid" ||
             resourceName == "/level2/images/towercannonright/frame005.pid")
    {
        pPid->offsetX += 2;
    }
    else if (resourceName.find("/images/powderkeg/frame") != std::string::npos)
    {
        pPid->offsetY -= 40;
    }
    else if (resourceName.find("/level8/images/gabrielcannon/frame") != std::string::npos)
    {
        pPid->offsetY -= 80;
    }
    else if (resourceName.find("/images/ratbomb/frame") != std::string::npos)
    {
        pPid->offsetY -= 40;
    }
    else if (resourceName == "/claw/images/frame383.pid" ||
        resourceName == "/claw/images/frame384.pid" ||
        resourceName == "/claw/images/frame385.pid" ||
        resourceName == "/claw/images/frame386.pid" ||
        resourceName == "/claw/images/frame387.pid" ||
        resourceName == "/claw/images/frame388.pid" ||
        resourceName == "/claw/images/frame389.pid")
    {
        pPid->offsetY = 0;
    }
    else if (resourceName.find("/images/breakjem/") != std::string::npos)
    {
        pPid->offsetY = 0;
    }
}

// Le animazioni si usano come sono nel gioco: qui sotto non si ritocca niente
void OnAniLoaded(const char* resource, WapAni* pAni)
{
}
