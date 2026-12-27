#ifndef ACTORCOMPONENT_H_
#define ACTORCOMPONENT_H_

#include <memory>
#include <stdint.h>
#include <functional>

#include "../Util/StringUtil.h"

#include "ActorTemplates.h"

#include "../SharedDefines.h"
#include "ActorFactory.h"

// Un pezzo di attore: posizione, immagine, fisica, salute...
class ActorComponent
{
    friend class ActorFactory;

public:
    virtual ~ActorComponent() { m_pOwner.reset(); }

    // TODO: da scrivere: dovrebbe essere usata dappertutto
    // void Destroy();

    // Le riscrive ogni componente vero e proprio
    virtual bool VInit(TiXmlElement* data) = 0;
    virtual void VPostInit() { }
    virtual void VPostPostInit() { }
    // Chi arriva qui non ha niente da fare a ogni fotogramma: il personaggio smette di chiamarlo
    virtual void VUpdate(uint32 msDiff) { m_bNeedsUpdate = false; }
    bool NeedsUpdate() const { return m_bNeedsUpdate; }
    virtual void VOnChanged() { }

    // Per un eventuale editor
    virtual TiXmlElement* VGenerateXml() { return NULL; }

    // Va scritta da ogni famiglia di componenti
    virtual const char* VGetName() const = 0;

    virtual uint32 VGetId() const { return GetIdFromName(VGetName()); }
    static uint32 GetIdFromName(const char* componentName)
    {
        return HashName(componentName);
    }

    virtual void VOnWorldFinishedLoading() { }

protected:
    StrongActorPtr m_pOwner;

private:
    bool m_bNeedsUpdate = true;
    void SetOwner(StrongActorPtr pOwner) { m_pOwner = pOwner; }
};

#endif
