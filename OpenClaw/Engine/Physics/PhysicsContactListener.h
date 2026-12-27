#ifndef __PHYSICSCONTACTLISTENER_H__
#define __PHYSICSCONTACTLISTENER_H__

#include <Box2D/Box2D.h>

// Chiamata da Box2D quando due corpi si toccano o si lasciano
class PhysicsContactListener : public b2ContactListener
{
public:
    virtual void BeginContact(b2Contact* pContact) override;
    virtual void EndContact(b2Contact* pContact) override;

    virtual void PreSolve(b2Contact* pContact, const b2Manifold* pOldManifold) override;
    virtual bool NeedsImpactTime(b2Contact* pContact) override;
    virtual void PostSolve(b2Contact* pContact, const b2ContactImpulse* pImpulse) override;
};

#endif