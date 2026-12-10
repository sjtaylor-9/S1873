// g++ MakePlotsSam_v2.cxx -O2 -std=c++17 `root-config --cflags --libs` -pthread -I$GRSISYS/include -L$GRSISYS/lib `grsi-config --cflags --all-libs --GRSIData-libs` -I$GRSISYS/GRSIData/include -L$GRSISYS/GRSIData/lib -o MakePlotsSam
// STL
#include <iostream>
#include <iomanip>
#include <fstream>
#include <vector>
#include <string>
#include <unordered_map>
#include <stdexcept>
#include <algorithm>
#include <thread>
#include <mutex>

#include <filesystem> // C++17
namespace fs = std::filesystem;

// ROOT Headers
#include "TStopwatch.h"
#include "TROOT.h"
#include "TApplication.h"
#include "TSystem.h"
#include "TSystemDirectory.h"
#include "TString.h"
#include "TObjArray.h"
#include "TObjString.h"
#include "TFile.h"
#include "TTree.h"
#include "TTreeReader.h"
#include "TTreeReaderValue.h"
#include "TBranch.h"
#include "TChain.h"
#include "TCanvas.h"
#include "TStyle.h"
#include "TCutG.h"
#include "TH1.h"
#include "TH1F.h"
#include "TH2F.h"
#include "TGraph.h"
#include "TGraphErrors.h"
#include "TMath.h"
#include "TLine.h"
#include "TSRIM.h"
#include "TText.h"
#include "TLegend.h"
#include "TF1.h"

// GRSI
#include "TEnv.h"
#include "TParserLibrary.h"
#include "TReaction.h"


Double_t r2d = TMath::RadToDeg();
Double_t d2r = TMath::DegToRad();

/////////////////////
//
// Gates
//
////////////////////

double tig_tig_T[2] = {-100, 100};      // TIGRESS - TIGRESS Timing.
double tig_emma_T[2] = {450, 700};     // TIGRESS - EMMA Timing (main peak).
double tig_emmasi_T[2] = {450, 700};   // TIGRESS - EMMA Si Timing.
double tig_emmaic_T[2] = {450, 700};   // TIGRESS - EMMA IC Timing.
double s3_emma_T[2] = {450, 750};       // S3 - EMMA Timing.

bool gate1D(Double_t value, Double_t min, Double_t max){
  return min < value && value < max;
}

/////////////////////
//
// Histogram definitions
//
// To ADD a histogram:    add one line to HistSpecs() below, then call
//                        h_xxx->Fill(...) in FillWorker.
// To DELETE a histogram: delete its line in HistSpecs() (and its Fill call).
// Booking, per-thread copies, merging, styling and writing are automatic.
//
////////////////////

struct HistSpec {
    std::string name;    // object name, also the key used in HistSet::Get()
    std::string title;   // histogram title
    std::string xTitle;
    std::string yTitle;  // 1D: label of the counts axis, 2D: label of the y axis
    int    nBinsX = 0;
    double xMin   = 0;
    double xMax   = 0;
    int    nBinsY = 0;   // 0 => 1D histogram, >0 => 2D histogram
    double yMin   = 0;
    double yMax   = 0;
    int    color  = kBlack;  // line colour (1D only)

    bool Is2D() const { return nBinsY > 0; }

    // Create a detached (not owned by any TFile/gDirectory) histogram of the right type.
    TH1* Make(const std::string& objName) const {
        TH1* h = nullptr;
        if (Is2D()) h = new TH2F(objName.c_str(), title.c_str(), nBinsX, xMin, xMax, nBinsY, yMin, yMax);
        else        h = new TH1F(objName.c_str(), title.c_str(), nBinsX, xMin, xMax);
        h->SetDirectory(nullptr);
        return h;
    }
};

// Helpers so each table line reads clearly
HistSpec Hist1D(const std::string& name, const std::string& title,
                const std::string& xTitle, const std::string& yTitle,
                int nx, double xmin, double xmax, int color = kBlue + 1) {
    HistSpec s;
    s.name = name; s.title = title; s.xTitle = xTitle; s.yTitle = yTitle;
    s.nBinsX = nx; s.xMin = xmin; s.xMax = xmax; s.color = color;
    return s;
}

HistSpec Hist2D(const std::string& name, const std::string& title,
                const std::string& xTitle, const std::string& yTitle,
                int nx, double xmin, double xmax,
                int ny, double ymin, double ymax) {
    HistSpec s;
    s.name = name; s.title = title; s.xTitle = xTitle; s.yTitle = yTitle;
    s.nBinsX = nx; s.xMin = xmin; s.xMax = xmax;
    s.nBinsY = ny; s.yMin = ymin; s.yMax = ymax;
    return s;
}

const std::vector<HistSpec>& HistSpecs() {
    static const std::vector<HistSpec> specs = {
        //      name                          title                                                         xTitle                           yTitle                 nBinsX xMin xMax
        // ===================== Recoil angle analysis ===================== //
        Hist1D("hrecoilTheta",                "Recoil angles PID gated",                                    "#theta [deg]",                 "Counts / 0.1 deg",     100,   0,   10),        
        Hist1D("hEx_RecThetaAboveEMMAaccep",  "Ex PID gated and recoil angles > 4.2 deg",                   "E_{x} [MeV]",                  "Counts /  120 MeV",    125,   0,   15),
        Hist1D("hEx_RecThetaInEMMAaccep",     "Ex PID gated and recoil angles < 4.2 deg",                   "E_{x} [MeV]",                  "Counts /  120 MeV",    125,   0,   15),
        Hist1D("hEx_RecThetaAbove5_2deg",     "Ex PID gated and recoil angles > 5.2 deg",                   "E_{x} [MeV]",                  "Counts /  120 MeV",    125,   0,   15),        
        Hist1D("hdopE_RecThetaInEMMAaccep",   "Dopple corrected addback energy. Recoil #theta < 4.2 deg",   "Doppler corrected Energy [keV]","Counts /  10 keV",    1000,  0,   10000),                
        Hist1D("hdopE_RecThetaAboveEMMAaccep","Dopple corrected addback energy. Recoil #theta > 4.2 deg",   "Doppler corrected Energy [keV]","Counts /  10 keV",    1000,  0,   10000),                    
        Hist1D("hdopE_RecThetaAbove5_2deg",   "Dopple corrected addback energy. Recoil #theta > 5.2 deg",   "Doppler corrected Energy [keV]","Counts /  10 keV",    1000,  0,   10000),                            
        // ================================================================= //
        Hist1D("hEx",                        "^{21}Ne Excitation Energy",                "E_{x} [MeV]",      "Counts / 10 keV",                    1500,  0,    15),
        Hist1D("hdopE_addback_gated",        "TIGRESS doppler corrected addback energy", "Doppler corrected Energy [keV]", "Counts / 5 keV",       2000,  0,    10000),
        Hist1D("hE_addback_gated",           "TIGRESS addback energy",                   "E_{#gamma} [keV]", "Counts / 1 keV",                     10000, 0,    10000),    
        Hist1D("hexc_6408keVGated",          "Ex gated on 6408 keV gamma",               "Ex [MeV]",         "Counts / 120 keV",                   125,   0,    15),
        Hist1D("hexc_1567keVGated",          "Ex gated on 1567 keV gamma",               "Ex [MeV]",         "Counts / 120 keV",                   125,   0,    15),    
        Hist1D("hexc_4556keVGated",          "Ex gated on 4556 keV gamma",               "Ex [MeV]",         "Counts / 120 keV",                   125,   0,    15),    
        Hist1D("hexc_1120keVGated",          "Ex gated on 1120 keV gamma",               "Ex [MeV]",         "Counts / 120 keV",                   125,   0,    15),    
        Hist1D("hexc_1934keVGated",          "Ex gated on 1934 keV gamma",               "Ex [MeV]",         "Counts / 120 keV",                   125,   0,    15),                
        Hist1D("hexc_6767keVGated",          "Ex gated on 6767 keV gamma",               "Ex [MeV]",         "Counts / 120 keV",                   125,   0,    15),        
        Hist1D("hexc_2015keVGated",          "Ex gated on 2015 keV gamma",               "Ex [MeV]",         "Counts / 120 keV",                   125,   0,    15),
        Hist1D("hdopE_ExGated",              "TIGRESS Doppler corrected energy Ex gated","Doppler corrected energy [keV]", "Counts / 10 keV",      1000,  0,    10000),
        Hist1D("hexc_reverseGated_1930keV",  "Ex reverse gated on 1934 keV gamma","Doppler corrected energy [keV]", "Counts / 120 keV",         125,   0,    15),
        Hist1D("hreverseGate_62_69",         "Reverse gate on Ex 6.2-6.9 MeV",           "Doppler corrected energy [keV]", "Counts / 10 keV",      1000,   0,   10000),
        Hist1D("hreverseGate_43_52",         "Reverse gate on Ex 4.3-5.2 MeV",           "Doppler corrected energy [keV]", "Counts / 10 keV",      1000,   0,   10000),
        Hist1D("hreverseGate_52_59",         "Reverse gate on Ex 5.3-5.9 MeV",           "Doppler corrected energy [keV]", "Counts / 10 keV",      1000,   0,   10000),
        Hist1D("hreverseGate_36_405",        "Reverse gate on Ex 3.6-4.05 MeV",           "Doppler corrected energy [keV]", "Counts / 10 keV",      1000,   0,   10000),
        Hist1D("hreverseGate_695_73",        "Reverse gate on Ex 6.95-7.3 MeV",           "Doppler corrected energy [keV]", "Counts / 10 keV",      1000,   0,   10000),
        Hist1D("hreverseGate_73_79",         "Reverse gate on Ex 7.3-7.9 MeV",           "Doppler corrected energy [keV]", "Counts / 10 keV",      1000,   0,   10000),

        // 1D example with a different colour:
        // Hist1D("hMyNewHist",         "My new histogram",                         "x (units)",      "Counts",           100,   0,    100,    kRed + 1),
        //
        //      name                    title                                                   xTitle                              yTitle                            nBinsX     xMin     xMax    nBinsY yMin   yMax
        Hist2D("hs3_v_recoilTheta",     "Corrected S3 energy vs Recoil angle PID gated",        "#theta [deg]",                     "S3 energy [keV]",                100,       0,       10,     1000,   0,    10000),
        Hist2D("hexc_v_recoilTheta",    "^{21}Ne excitation energy vs Recoil angle PID gated",  "#theta [deg]",                     "S3 excitation energy [MeV]",     100,       0,       10,     1500,   0,    15),        
        Hist2D("hEx_vs_dopE",           "E_{x} vs Doppler corrected Energy",                    "Doppler corrected Energy [keV]",   "E_{x} [MeV]",                    10000, 0,      10000,  1500,   0,    15),
        Hist2D("hdopE_v_recV",          "Doppler corrected addback E vs recoil beta",           "Recoil vec [1/c]",                 "Doppler corrected Energy [keV]", 1000,  0.075,  0.088,  10000,  0, 10000),
        Hist2D("hdopE_v_tigEmTof",      "Doppler corrected addback E vs TIG-EMMA Time diff",    "Tig - EMMA time difference [s]",   "Doppler corrected Energy [keV]", 1000,  -2000,  4000,   10000,  0, 10000),
        Hist2D("hexcE_695_73Gated_v_dopE", "E_{x} vs Doppler corrected Energy",                 "Doppler corrected Energy [keV]",   "E_{x} [MeV]",                    1000,  0,      10000,  125,    0,    15),
        
    };
    return specs;
}

void StyleHist(TH1* h, const HistSpec& s) {
    h->SetTitle(s.title.c_str());
    h->GetXaxis()->SetTitle(s.xTitle.c_str());
    h->GetYaxis()->SetTitle(s.yTitle.c_str());
    h->GetXaxis()->CenterTitle();
    h->GetYaxis()->CenterTitle();
    if (!s.Is2D()) {
        h->SetLineColor(s.color);
        h->SetLineWidth(2);
    }
}

// One HistSet = one full copy of every histogram in HistSpecs().
// Each thread gets its own, so no locking is needed while filling.
class HistSet {
public:
    // suffix makes object names unique per thread, e.g. "hEx_thread2"
    explicit HistSet(const std::string& suffix) {
        for (const auto& s : HistSpecs()) {
            fHists[s.name] = s.Make(s.name + suffix);
        }
    }

    // Look up a histogram by its spec name. Do this ONCE before the event loop
    // and keep the pointer, so there is no string lookup per entry.
    //   TH1F* h1 = hs.Get("hEx");            // 1D (TH1F is the default type)
    //   TH2F* h2 = hs.Get<TH2F>("hMy2D");    // 2D
    // Throws if the name is unknown or the histogram is not of the requested type.
    template <typename T = TH1F>
    T* Get(const std::string& name) const {
        auto it = fHists.find(name);
        if (it == fHists.end()) {
            throw std::runtime_error("HistSet: no histogram named '" + name + "' in HistSpecs()");
        }
        T* h = dynamic_cast<T*>(it->second);
        if (!h) {
            throw std::runtime_error("HistSet: histogram '" + name + "' is not of the requested type (1D vs 2D mismatch?)");
        }
        return h;
    }

    void DeleteAll() {
        for (auto& kv : fHists) delete kv.second;
        fHists.clear();
    }

private:
    std::unordered_map<std::string, TH1*> fHists;
};


void FillWorker(const char* inputFile,
                Long64_t startEntry,
                Long64_t endEntry,
                int threadID,
                const HistSet& hs
            ) {
    // ==================== SRIM energy loss analysis ==================== //
    TSRIM * srim_17oC = new TSRIM;
    srim_17oC->ReadEnergyLossFile("O17_in_C.txt"); // Eloss in Carbon
    TSRIM * srim_17oLiF = new TSRIM;
    srim_17oLiF->ReadEnergyLossFile("O17_in_LiF.txt"); // Eloss in LiF
    double EBeam = 68.0;
    if (threadID == 0) {
        printf("Beam energy: %f MeV\n", EBeam);
        printf("Target characteristics: 0.39 \u03BCm LiF + 0.14 \u03BCm Carbon\n");
    }
    double targetThicknessum = 0.39;
    EBeam = srim_17oLiF->GetAdjustedEnergy(EBeam*1000,targetThicknessum/2.0,0.001)/1000.;
    if (threadID == 0) printf("Beam energy at the centre of the target: %f MeV\n", EBeam);
    // =================================================================== //
    TReaction *reac = new TReaction("o17", "li7", "h3", "ne21", EBeam, 0, true);

    // ---- Histogram handles for this thread (one line per histogram you fill) ---- //
    // Histogram type defaults to TH1F, must specify <TH2F> for 2D histograms
    // ===================== Recoil angle analysis ===================== //
    TH1F* h_recoilTheta                 = hs.Get("hrecoilTheta");
    TH2F* h_s3E_v_recoilTheta           = hs.Get<TH2F>("hs3_v_recoilTheta");
    TH2F* h_exc_v_recoilTheta           = hs.Get<TH2F>("hexc_v_recoilTheta");
    TH1F* h_Ex_RecThetaAboveEMMAaccep   = hs.Get("hEx_RecThetaAboveEMMAaccep");
    TH1F* h_Ex_RecThetaInEMMAaccep      = hs.Get("hEx_RecThetaInEMMAaccep");
    TH1F* h_ExRecThetaAbove5_2deg       = hs.Get("hEx_RecThetaAbove5_2deg");
    TH1F* h_dopE_RecThetaInEMMAaccep    = hs.Get("hdopE_RecThetaInEMMAaccep");
    TH1F* h_dopE_RecThetaAboveEMMAaccep = hs.Get("hdopE_RecThetaAboveEMMAaccep");
    TH1F* h_dopE_RecThetaAbove5_2deg    = hs.Get("hdopE_RecThetaAbove5_2deg");    
    // ================================================================= //
    TH1F* h_Ex                      = hs.Get("hEx");
    TH1F* h_doppE_addback_gated     = hs.Get("hdopE_addback_gated");
    TH1F* h_E_addback_gated         = hs.Get("hE_addback_gated");
    TH2F* h_Ex_vs_dopE              = hs.Get<TH2F>("hEx_vs_dopE");
    TH2F* h_dopE_v_recV             = hs.Get<TH2F>("hdopE_v_recV");
    TH2F* h_dopE_v_tigEmTof         = hs.Get<TH2F>("hdopE_v_tigEmTof");
    TH1F* h_exc_6408keVGated        = hs.Get("hexc_6408keVGated");
    TH1F* h_exc_1567keVGated        = hs.Get("hexc_1567keVGated");
    TH1F* h_exc_4556keVGated        = hs.Get("hexc_4556keVGated");
    TH1F* h_exc_1120keVGated        = hs.Get("hexc_1120keVGated");
    TH1F* h_exc_1934keVGated        = hs.Get("hexc_1934keVGated");
    TH1F* h_exc_6767keVGated        = hs.Get("hexc_6767keVGated");
    TH1F* h_exc_2015keVGated        = hs.Get("hexc_2015keVGated");
    TH1F* h_dopE_ExGated            = hs.Get("hdopE_ExGated");
    TH1F* h_exc_reverseGated_1930keV= hs.Get("hexc_reverseGated_1930keV");
    TH1F* h_reverseGate_62_69       = hs.Get("hreverseGate_62_69");
    TH1F* h_reverseGate_43_52       = hs.Get("hreverseGate_43_52");
    TH1F* h_reverseGate_52_59       = hs.Get("hreverseGate_52_59");
    TH1F* h_reverseGate_36_405      = hs.Get("hreverseGate_36_405");
    TH1F* h_reverseGate_695_73      = hs.Get("hreverseGate_695_73");
    TH2F* h_excE_695_73Gated_v_dopE = hs.Get<TH2F>("hexcE_695_73Gated_v_dopE");
    TH1F* h_reverseGate_73_79       = hs.Get("hreverseGate_73_79");

    // Each thread creates its own TChain
    TChain* chain = new TChain("Data");
    chain->Add(inputFile);

    // Use TTreeReader for thread-safe access
    TTreeReader reader(chain);
    reader.SetEntriesRange(startEntry, endEntry);

    // Set branch addresses
    TTreeReaderValue<Int_t> runN(reader, "runN");
    TTreeReaderValue<Float_t> icESum(reader, "icESum");
    TTreeReaderValue<Bool_t> NeGate(reader, "NeGate");
    TTreeReaderValue< std::vector< Float_t >> fpSiE(reader, "fpSiE");
    TTreeReaderValue< std::vector< Float_t >> tigEmTof(reader, "tigEmTof");
    TTreeReaderValue< std::vector< Float_t >> s3EmTof(reader, "s3EmTof");
    TTreeReaderValue<std::vector<  Float_t >> addDoppRaw(reader, "addDoppRaw");    // Uncorrected for Doppler shift
    TTreeReaderValue< std::vector< Float_t >> addDopp(reader, "addDopp");       // Dopplershift corrected
    TTreeReaderValue< std::vector< Float_t >> addDopp_TigS3Emma(reader, "addDopp_TigS3Emma");
    TTreeReaderValue< std::vector< Float_t >> s3PixRing(reader, "s3PixRing");
    TTreeReaderValue< std::vector< Float_t >> s3PixSect(reader, "s3PixSect");
    TTreeReaderValue< std::vector< Float_t >> s3Theta(reader, "s3Theta");
    TTreeReaderValue< std::vector< Float_t >> s3ThetaCm(reader, "s3ThetaCm");
    TTreeReaderValue< std::vector< Float_t >> s3E(reader, "s3E");
    TTreeReaderValue< std::vector< Float_t >> s3EDLTarCor(reader, "s3EDLTarCor");
    TTreeReaderValue< std::vector< Float_t >> excE(reader, "excE");
    TTreeReaderValue< std::vector< Float_t >> excEDLTarCor(reader, "excEDLTarCor");
    TTreeReaderValue< std::vector< Float_t >> pgacXPos(reader, "pgacXPos");
    TTreeReaderValue< std::vector< Float_t >> s3RecKin(reader, "s3RecKin");
    TTreeReaderValue< std::vector< Float_t >> s3RecTheta(reader, "s3RecTheta");

    TFile *cutFile = new TFile("cuts.root", "READ");
    TCutG *Neon_Gate = (TCutG *)cutFile->Get("neon_cut_sam");

    while (reader.Next()) {
        Long64_t entry = reader.GetCurrentEntry();
        if (threadID == 0 && entry % 250000 == 0) {
            std::cerr << setiosflags(std::ios::fixed) << "Thread 0, Entry " << entry << " of " << endEntry << ", " << 100 * entry / endEntry << "% complete" << "\r" << std::flush;
        }

        Float_t icSum = *icESum;
        bool passNeGate = false;
        for (size_t k = 0; k < fpSiE->size(); ++k) {
            if (Neon_Gate->IsInside(icSum + fpSiE->at(k), icSum)) {   // 21Ne PID gate
                passNeGate = true;
                break;
            }
        }
        if (!passNeGate) continue;

        size_t nEm = pgacXPos->size();
        size_t nTig = (nEm > 0) ? (tigEmTof->size() / nEm) : 0;

        for (size_t indS3 = 0; indS3 < s3PixRing->size(); indS3++) {
            if (indS3 >= s3E->size() || indS3 >= s3Theta->size() || indS3 >= s3ThetaCm->size() || indS3 >= excE->size()) {
                break;
            }
            if (s3Theta->size() > s3PixRing->size()) {
                break;
            }

            // Require THIS specific S3 hit (indS3) to pass the S3-EMMA TOF gate (450 - 750)
            if (indS3 >= s3EmTof->size() || !gate1D(s3EmTof->at(indS3), s3_emma_T[0], s3_emma_T[1])) {
                continue;
            }

            // Define useful variables for observables
            Float_t excitEnergyCor = excEDLTarCor->at(indS3);
            Float_t s3EnergyCor    = s3EDLTarCor->at(indS3);
            Float_t recoilKin      = s3RecKin->at(indS3);                       // Recoil kinetic energy [MeV]
            double recoilBeta      = reac->AnalysisBeta(recoilKin * 1e-3, 3);   // Recoil velocity [1/c]
            double recoilTheta     = s3RecTheta->at(indS3);                     // Recoil angle [deg] 

            for (size_t indTig = 0; indTig < nTig; indTig++) {
                size_t idxAddDopp = indS3 * nTig + indTig;
                if (idxAddDopp < addDopp->size() &&
                    addDopp->at(idxAddDopp) > 15.0 &&
                    gate1D(tigEmTof->at(indTig), tig_emma_T[0], tig_emma_T[1])) {
                    
                    // Fill triple coincidence, PID gated, Compton suppressed histograms here
                    h_Ex->Fill(excitEnergyCor);
                    h_doppE_addback_gated->Fill(addDopp->at(idxAddDopp));
                    h_E_addback_gated->Fill(addDoppRaw->at(indTig));
                    h_Ex_vs_dopE->Fill(addDopp->at(idxAddDopp), excitEnergyCor);
                    h_dopE_v_recV->Fill(recoilBeta, addDopp->at(idxAddDopp));
                    
                    // ================= Recoil angle analysis =================== //
                    h_recoilTheta->Fill(recoilTheta);
                    h_s3E_v_recoilTheta->Fill(recoilTheta, s3EnergyCor);
                    h_exc_v_recoilTheta->Fill(recoilTheta, excitEnergyCor);
                    if (recoilTheta > 4.2) {
                        h_Ex_RecThetaAboveEMMAaccep->Fill(excitEnergyCor);
                        h_dopE_RecThetaAboveEMMAaccep->Fill(addDopp->at(idxAddDopp));
                    }
                    if (recoilTheta <= 4.2) {
                        h_Ex_RecThetaInEMMAaccep->Fill(excitEnergyCor);
                        h_dopE_RecThetaInEMMAaccep->Fill(addDopp->at(idxAddDopp));
                    }
                    if (recoilTheta > 5.2) {
                        h_ExRecThetaAbove5_2deg->Fill(excitEnergyCor);
                        h_dopE_RecThetaAbove5_2deg->Fill(addDopp->at(idxAddDopp));
                    }
                    // =========================================================== //
                    // =========== Gamma gated excitation energy plots =========== //
                    if (addDopp->at(idxAddDopp) > 6366.0 && addDopp->at(idxAddDopp) < 6474.0) { // 3 sigma gate on 6408 keV gamma (8.155 --> 1.745)
                        h_exc_6408keVGated->Fill(excitEnergyCor);
                    }
                    if (addDopp->at(idxAddDopp) > 1543.4 && addDopp->at(idxAddDopp) < 1590.6) { // 3 sigma gate on 1567 keV gamma (4.433 --> 2.866)
                        h_exc_1567keVGated->Fill(excitEnergyCor);
                    }
                    if (addDopp->at(idxAddDopp) > 4528.0 && addDopp->at(idxAddDopp) < 4592.0) { // 3 sigma gate on 4556 keV gamma (7.420 --> 2.866)
                        h_exc_4556keVGated->Fill(excitEnergyCor);
                    }
                    if (addDopp->at(idxAddDopp) > 1105.9 && addDopp->at(idxAddDopp) < 1138.1) { // 3 sigma gate on 1120 keV gamma (2.866 --> 1.745)
                        h_exc_1120keVGated->Fill(excitEnergyCor);
                    }
                    if (addDopp->at(idxAddDopp) > 1834.7 && addDopp->at(idxAddDopp) < 2032.8) { // 3 sigma gate on 1934 keV gamma (5.818 --> 3.883)
                        h_exc_1934keVGated->Fill(excitEnergyCor);
                    }
                    if (addDopp->at(idxAddDopp) > 6724.9 && addDopp->at(idxAddDopp) < 6797.8) {
                        h_exc_6767keVGated->Fill(excitEnergyCor);
                    }
                    if (addDopp->at(idxAddDopp) > 6185 && addDopp->at(idxAddDopp) < 6225) { // 3 sigma gate on 2015 keV gamma
                        h_exc_2015keVGated->Fill(excitEnergyCor);
                    }
                    // =========================================================== //
                    //  ===================== Reverse gates ====================== //
                    if (excitEnergyCor > 5.2 && excitEnergyCor < 6.2) {
                        h_dopE_ExGated->Fill(addDopp->at(idxAddDopp));
                        h_excE_695_73Gated_v_dopE->Fill(excitEnergyCor, addDopp->at(idxAddDopp));
                    }
                    if (excitEnergyCor > 6.2 && excitEnergyCor < 6.9) {
                        h_reverseGate_62_69->Fill(addDopp->at(idxAddDopp));
                    }
                    if (excitEnergyCor > 4.3 && excitEnergyCor < 5.2) {
                        h_reverseGate_43_52->Fill(addDopp->at(idxAddDopp));
                    }
                    if (excitEnergyCor > 5.2 && excitEnergyCor < 5.9) {
                        h_reverseGate_52_59->Fill(addDopp->at(idxAddDopp));
                    }
                    if (excitEnergyCor > 3.6 && excitEnergyCor < 4.05) {
                        h_reverseGate_36_405->Fill(addDopp->at(idxAddDopp));
                    }
                    if (excitEnergyCor > 6.95 && excitEnergyCor < 7.3) {
                        h_reverseGate_695_73->Fill(addDopp->at(idxAddDopp));
                        h_excE_695_73Gated_v_dopE->Fill(addDopp->at(idxAddDopp), excitEnergyCor);
                    }
                    if (excitEnergyCor > 7.46 && excitEnergyCor < 7.911) {
                        h_reverseGate_73_79->Fill(addDopp->at(idxAddDopp));
                    }
                    // =========================================================== //
                } // end of TIG-EMMA time gate and gamma noise threshold condition
            } // end of loop over TIGRESS multi
        

        for (size_t indTigEmTof = 0; indTigEmTof < tigEmTof->size(); indTigEmTof++) {
            for (size_t indTig = 0; indTig < nTig; indTig++) {
                if (indTigEmTof == indTig) { // Apply 1-to-1 checks (indTof==indTig), because we should only fill the energy histogram for matching TOF sub-entries   
                    h_dopE_v_tigEmTof->Fill(tigEmTof->at(indTigEmTof), addDopp->at(indTig));
                } // end of 1-1 index check
            } // end of loop over TIGRESS multi
        } // end of loop over TIGRESS-EMMA TOF size
        
        } // end of loop over S3 pixel multi


    } // end while loop over reader

    cutFile->Close();
    delete cutFile;
    delete chain;
    std::cout << "Filled Histograms in thread " << threadID << std::endl;
}

void MakePlotsMT(const char* inputFile, const char* outputFile = "ExPlot.root", int nThreads = 4) {
    if (nThreads < 1) nThreads = 1;
    if (nThreads > 1) {
        ROOT::EnableThreadSafety();
    }

    // Check total entries first
    TChain* checkChain = new TChain("Data");
    int nFiles = checkChain->Add(inputFile);
    Long64_t totalEntries = checkChain->GetEntries();
    delete checkChain;

    if (nFiles == 0 || totalEntries == 0) {
        std::cerr << "Error: No entries found in " << inputFile << std::endl;
        return;
    }

    if (totalEntries < nThreads) {
        nThreads = 1;
    }

    std::cout << "Loaded " << nFiles << " file(s) with " << totalEntries
              << " entries. Running with " << nThreads << " thread(s)..." << std::endl;

    // Book a full set of histograms for every thread (automatic, from HistSpecs())
    std::vector<HistSet> threadSets;
    threadSets.reserve(nThreads);
    for (int t = 0; t < nThreads; ++t) {
        threadSets.emplace_back("_thread" + std::to_string(t));
    }

    // Launch worker threads
    std::vector<std::thread> threads;
    Long64_t entriesPerThread = totalEntries / nThreads;

    for (int t = 0; t < nThreads; ++t) {
        Long64_t startEntry = t * entriesPerThread;
        Long64_t endEntry = (t == nThreads - 1) ? totalEntries : startEntry + entriesPerThread;
        threads.emplace_back(FillWorker, inputFile, startEntry, endEntry, t, std::cref(threadSets[t]));
    }

    for (auto& th : threads) {
        th.join();
    }
    std::cout << "\nAll threads finished. Merging histograms..." << std::endl;

    // Merge: build one final histogram per spec and add every thread's copy into it
    std::vector<TH1*> finals;
    for (const auto& s : HistSpecs()) {
        TH1* h = s.Make(s.name);
        StyleHist(h, s);
        for (auto& set : threadSets) {
            h->Add(set.Get<TH1>(s.name));
        }
        std::cout << "Total filled counts in " << s.name << ": " << h->GetEntries() << std::endl;
        finals.push_back(h);
    }
    for (auto& set : threadSets) set.DeleteAll();

    // Save every histogram, plus one canvas each, to the output ROOT file
    TFile* out = new TFile(outputFile, "RECREATE");
    for (TH1* h : finals) {
        //TCanvas c(Form("c_%s", h->GetName()), h->GetTitle(), 900, 600);
        h->Draw(h->InheritsFrom(TH2::Class()) ? "COLZ" : "HIST");
        //c.Update();
        h->Write();
        //c.Write();
    }
    out->Close();
    std::cout << "Saved " << finals.size() << " histogram(s) to " << outputFile << std::endl;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <input.root> [output.root] [nThreads]" << std::endl;
        return 1;
    }
    const char* inFile  = argv[1];
    const char* outFile = (argc >= 3) ? argv[2] : "ExPlot.root";
    int nThreads        = (argc >= 4) ? std::stoi(argv[3]) : 4;

    std::string grsi_path = getenv("GRSISYS"); // Finds the GRSISYS path to be used by other parts of the grsisort code
    if (grsi_path.length() > 0){
        grsi_path += "/";
    }
    // Read in grsirc in the GRSISYS directory to set user defined options on grsisort startup
    grsi_path += ".grsirc";
    gEnv->ReadFile(grsi_path.c_str(), kEnvChange);
    TParserLibrary::Get()->Load();

    MakePlotsMT(inFile, outFile, nThreads);
    return 0;
}