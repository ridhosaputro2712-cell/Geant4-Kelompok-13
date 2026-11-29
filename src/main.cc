#include "G4RunManager.hh"
#include "G4ios.hh"
#include "G4VUserDetectorConstruction.hh"
#include "G4VUserActionInitialization.hh"
#include "G4VUserPrimaryGeneratorAction.hh"
#include "G4UserRunAction.hh"
#include "G4UserEventAction.hh"
#include "G4UserSteppingAction.hh"
#include "G4NistManager.hh"
#include "G4Box.hh"
#include "G4LogicalVolume.hh"
#include "G4PVPlacement.hh"
#include "G4VPhysicalVolume.hh"
#include "G4Material.hh"
#include "G4ParticleGun.hh"
#include "G4Electron.hh"
#include "G4ParticleDefinition.hh"
#include "G4SystemOfUnits.hh"
#include "G4ThreeVector.hh"
#include "G4VisAttributes.hh"
#include "G4Colour.hh"
#include "G4Run.hh"
#include "G4Event.hh"
#include "G4Step.hh"
#include "G4StepPoint.hh"
#include "G4Track.hh"
#include "G4TouchableHandle.hh"
#include "G4UIExecutive.hh"
#include "G4UImanager.hh"
#include "G4VisExecutive.hh"
#include "FTFP_BERT.hh"
#include "G4EmStandardPhysics_option4.hh"
#include <array>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <locale>
#include <memory>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
constexpr int kLayers = 40;
constexpr double kDz = 5.0 * mm;
constexpr double kThickness = kLayers * kDz;
constexpr double kWidth = 20.0 * cm;
constexpr double kEnergy = 1.0 * GeV;

class Detector final : public G4VUserDetectorConstruction {
public:
  G4VPhysicalVolume* Construct() override {
    auto* nist = G4NistManager::Instance();
    auto* vacuum = nist->FindOrBuildMaterial("G4_Galactic");
    auto* lead = nist->FindOrBuildMaterial("G4_Pb");
    auto* worldSolid = new G4Box("World", 30*cm, 30*cm, 30*cm);
    auto* world = new G4LogicalVolume(worldSolid, vacuum, "World");
    auto* worldPV = new G4PVPlacement(nullptr, G4ThreeVector(), world,
        "World", nullptr, false, 0, true);
    auto* blockSolid = new G4Box("LeadBlock", kWidth/2, kWidth/2, kThickness/2);
    auto* block = new G4LogicalVolume(blockSolid, lead, "LeadBlock");
    new G4PVPlacement(nullptr, G4ThreeVector(), block, "LeadBlock", world, false, 0, true);
    auto* layerSolid = new G4Box("LeadLayer", kWidth/2, kWidth/2, kDz/2);
    layer_ = new G4LogicalVolume(layerSolid, lead, "LeadLayer");
    for (int i=0; i<kLayers; ++i) {
      const auto z = -kThickness/2 + (i+0.5)*kDz;
      new G4PVPlacement(nullptr, G4ThreeVector(0,0,z), layer_, "LeadLayer", block,
                        false, i, true);
    }
    world->SetVisAttributes(G4VisAttributes::GetInvisible());
    layer_->SetVisAttributes(G4VisAttributes::GetInvisible());
    auto* outline = new G4VisAttributes(G4Colour(0.70,0.75,0.85));
    outline->SetForceWireframe(true);
    block->SetVisAttributes(outline);
    G4cout << "Lead radiation length = " << lead->GetRadlen()/cm << " cm" << G4endl;
    return worldPV;
  }
  const G4LogicalVolume* Layer() const { return layer_; }
private:
  G4LogicalVolume* layer_ = nullptr;
};

class Primary final : public G4VUserPrimaryGeneratorAction {
public:
  Primary() : gun_(1) {
    gun_.SetParticleDefinition(G4Electron::ElectronDefinition());
    gun_.SetParticleEnergy(kEnergy);
    gun_.SetParticlePosition(G4ThreeVector(0,0,-kThickness/2-1*mm));
    gun_.SetParticleMomentumDirection(G4ThreeVector(0,0,1));
  }
  void GeneratePrimaries(G4Event* event) override { gun_.GeneratePrimaryVertex(event); }
private:
  G4ParticleGun gun_;
};

struct LayerScore {
  double edep = 0.;
  long long electrons = 0, positrons = 0, photons = 0;
};
using Scores = std::array<LayerScore, kLayers>;

class RunOutput final : public G4UserRunAction {
public:
  void BeginOfRunAction(const G4Run* run) override {
    const auto suffix = std::to_string(run->GetRunID()) + ".csv";
    events_.open("events_run" + suffix, std::ios::out | std::ios::trunc);
    layers_.open("layers_run" + suffix, std::ios::out | std::ios::trunc);
    if (!events_ || !layers_) throw std::runtime_error("Cannot open output CSV files; check working directory permissions.");
    events_.imbue(std::locale::classic()); layers_.imbue(std::locale::classic());
    events_ << std::setprecision(12) << "event,edep_MeV,electron_births,positron_births,photon_births\n";
    layers_ << std::setprecision(12) << "event,layer,depth_center_cm,edep_MeV,electron_births,positron_births,photon_births\n";
  }
  void Save(int event, const Scores& scores) {
    LayerScore total;
    for (int i=0; i<kLayers; ++i) {
      const auto& s = scores[i];
      layers_ << event << ',' << i+1 << ',' << (i+0.5)*kDz/cm << ','
              << s.edep/MeV << ',' << s.electrons << ',' << s.positrons << ',' << s.photons << '\n';
      total.edep += s.edep;
      total.electrons += s.electrons; total.positrons += s.positrons; total.photons += s.photons;
    }
    events_ << event << ',' << total.edep/MeV << ',' << total.electrons << ','
            << total.positrons << ',' << total.photons << '\n';
  }
  void EndOfRunAction(const G4Run* run) override {
    events_.close(); layers_.close();
    if (!events_ || !layers_) throw std::runtime_error("Writing simulation output failed.");
    G4cout << "Completed events: " << run->GetNumberOfEvent() << G4endl;
  }
private:
  std::ofstream events_, layers_;
};

class EventScore final : public G4UserEventAction {
public:
  explicit EventScore(RunOutput* output) : output_(output) {}
  void BeginOfEventAction(const G4Event*) override { scores_ = Scores{}; }
  void EndOfEventAction(const G4Event* event) override { output_->Save(event->GetEventID(), scores_); }
  LayerScore& At(int index) { return scores_.at(index); }
private:
  RunOutput* output_;
  Scores scores_{};
};

class Stepping final : public G4UserSteppingAction {
public:
  Stepping(const Detector* detector, EventScore* event) : detector_(detector), event_(event) {}
  void UserSteppingAction(const G4Step* step) override {
    const auto* pre = step->GetPreStepPoint();
    const auto* pv = pre->GetPhysicalVolume();
    if (!pv || pv->GetLogicalVolume() != detector_->Layer()) return;
    const auto layer = pre->GetTouchableHandle()->GetCopyNumber();
    if (layer < 0 || layer >= kLayers) throw std::runtime_error("Invalid layer copy number");
    auto& s = event_->At(layer);
    s.edep += step->GetTotalEnergyDeposit();
    // This vector contains only new secondaries from this step, not all earlier steps.
    // The primary electron is never included. Production is attributed to the parent step's Pb layer.
    const auto* secondaries = step->GetSecondaryInCurrentStep();
    if (!secondaries) return;
    for (const auto* secondary : *secondaries) {
      switch (secondary->GetDefinition()->GetPDGEncoding()) {
        case 11: ++s.electrons; break;
        case -11: ++s.positrons; break;
        case 22: ++s.photons; break;
        default: break;
      }
    }
  }
private:
  const Detector* detector_;
  EventScore* event_;
};

class Actions final : public G4VUserActionInitialization {
public:
  explicit Actions(const Detector* detector) : detector_(detector) {}
  void Build() const override {
    SetUserAction(new Primary);
    auto* output = new RunOutput;
    SetUserAction(output);
    auto* event = new EventScore(output);
    SetUserAction(event);
    SetUserAction(new Stepping(detector_, event));
  }
private:
  const Detector* detector_;
};
} // namespace

int main(int argc, char** argv) {
  if (argc != 3 || (std::string(argv[1]) != "--batch" && std::string(argv[1]) != "--vis")) {
    std::cerr << "Usage: emshower --batch /path/run.mac OR emshower --vis /path/vis.mac\n";
    return 2;
  }
  try {
    const bool interactive = std::string(argv[1]) == "--vis";
    // Explicit sequential run manager: one CSV writer, no thread race or duplicate event IDs.
    auto manager = std::make_unique<G4RunManager>();
    auto* detector = new Detector;
    manager->SetUserInitialization(detector);
    auto* physics = new FTFP_BERT;
    physics->ReplacePhysics(new G4EmStandardPhysics_option4());
    physics->SetDefaultCutValue(0.1*mm);
    manager->SetUserInitialization(physics);
    manager->SetUserInitialization(new Actions(detector));
    auto* uiManager = G4UImanager::GetUIpointer();
    std::unique_ptr<G4VisExecutive> vis;
    std::unique_ptr<G4UIExecutive> ui;
    if (interactive) {
      ui = std::make_unique<G4UIExecutive>(1, argv, "qt");
      vis = std::make_unique<G4VisExecutive>();
      vis->Initialize();
    }
    manager->Initialize();
    const auto status = uiManager->ApplyCommand(G4String("/control/execute ") + argv[2]);
    if (status != 0) {
      std::cerr << "Geant4 macro failed, status=" << status << '\n';
      return 1;
    }
    if (ui) ui->SessionStart();
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << '\n';
    return 1;
  }
  return 0;
}
