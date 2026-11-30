#ifndef Test02TrackingAction_h
#define Test02TrackingAction_h 1

#include "G4UserTrackingAction.hh"
#include "G4VUserTrackInformation.hh"
#include "G4ThreeVector.hh"

#include <map>
#include "G4Threading.hh"

struct ParentInfo {
    G4String name;
    G4int pdg;
};

namespace Test02
{


class TrackingAction : public G4UserTrackingAction {
public:
    static G4ThreadLocal std::map<G4int, ParentInfo> *parentInfoMap;
    TrackingAction();
    virtual ~TrackingAction();
    void PreUserTrackingAction(const G4Track*) override ;
    static std::map<G4int, ParentInfo>* GetThreadLocalMap() {
       if (!parentInfoMap) {
           parentInfoMap = new std::map<G4int, ParentInfo>();
       }
       return parentInfoMap;
    }
    
};

class MyTrackInfo : public G4VUserTrackInformation {
public:
    explicit MyTrackInfo(const G4ThreeVector& startPos)
        : fStartPos(startPos), fN(0) {}
    // void Print() const override {}
    const G4ThreeVector& GetStartPos() const { return fStartPos; }
    G4int GetN() const        { return fN; }
    void  SetN(G4int n)       { fN = n; }
    void  ResetN()            { fN = 0; }
    G4int IncrementN()        { return ++fN; }   // 返回自增后的值，方便直接比较

private:
    G4int fN;
    const G4ThreeVector fStartPos;   
};

}
#endif
