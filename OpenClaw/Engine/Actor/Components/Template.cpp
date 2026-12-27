#include "Template.h"

const char* ConcreteComponent::g_Name = "ConcreteComponent";

// Legge i dati, falso se mancano
bool ConcreteComponent::VInit(TiXmlElement* data)
{
    assert(data != NULL);

    TiXmlElement* concreteElement = data->FirstChildElement("Concrete");
    if (concreteElement != NULL)
    {
        
    }
    else
    {
        return false;
    }

    return true;
}

void ConcreteComponent::VPostInit()
{

}

void ConcreteComponent::VPostPostInit()
{

}

void ConcreteComponent::VUpdate(uint32 msDiff)
{

}