#ifndef __RESOURCE_CORRECTION_H__
#define __RESOURCE_CORRECTION_H__

#include "../../SharedDefines.h"

// Alcune risorse di Monolith non sono perfette: per esempio hanno
// posizioni sbagliate. Qui si possono correggere

void OnPidLoaded(const char* resource, WapPid* pPid);
void OnAniLoaded(const char* resource, WapAni* pAni);

#endif