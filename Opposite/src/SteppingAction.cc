#include "SteppingAction.hh"
#include "TrackingAction.hh"
#include "DetectorConstruction.hh"

#include "G4SystemOfUnits.hh"
#include "G4SteppingManager.hh"
#include "G4Step.hh"
#include "G4Event.hh"
#include "G4RunManager.hh"
#include "G4LogicalVolume.hh"

#include "G4TrackStatus.hh"
#include "G4StepStatus.hh"

namespace Test02
{

  //....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

  SteppingAction::SteppingAction()
      : G4UserSteppingAction()
  {
  }

  //....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

  void SteppingAction::UserSteppingAction(const G4Step *step)
  {

    G4Track *track = step->GetTrack();

    // 动能一旦低于 15 MeV 立即停止（次级粒子，不含中微子）
    G4int apdg = std::abs(track->GetDefinition()->GetPDGEncoding());
    bool isNeutrino = (apdg == 12 || apdg == 14 || apdg == 16);
    if (track->GetParentID() > 0 && !isNeutrino && track->GetKineticEnergy() < 15.0 * MeV)
    {
      track->SetTrackStatus(fStopAndKill);
      return;
    }

    if (!fScoringVolume)
    {
      const auto detConstruction = static_cast<const DetectorConstruction *>(
          G4RunManager::GetRunManager()->GetUserDetectorConstruction());
      fScoringVolume = detConstruction->GetScoringVolume();
    }

    // get volume of the current step
    auto *info = static_cast<MyTrackInfo *>(track->GetUserInformation());
    if (!info)
      return; // 保险
    G4double labtime = step->GetPostStepPoint()->GetGlobalTime();
    G4int nStep = track->GetCurrentStepNumber(); // per-track
    const G4VProcess *proc = step->GetPostStepPoint()->GetProcessDefinedStep();
    G4String process = proc ? proc->GetProcessName() : "";
    // G4double dE = (step->GetTotalEnergyDeposit())/(step->GetTrack()->GetKineticEnergy());

    if (process == "Transportation" && nStep > 100000 && labtime > 1.0e-3 * s)
    { 
      if (info->IncrementN() > 10000){
        G4ThreeVector pos   = step->GetPostStepPoint()->GetPosition();
        G4double netDisp    = (pos - info->GetStartPos()).mag();
        G4double pathLen    = track->GetTrackLength();

        const G4double maxRatio   = 0.05;     // 净位移 < 5% 轨迹长度

        if (pathLen > 0.0 && netDisp < maxRatio * pathLen) {
            track->SetTrackStatus(fStopAndKill);
            return;                            // 后面 scoring 若需保留，见下方说明
        }
      }
    }
    else
    {
      info->ResetN();
    }
  }

  //....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

}
