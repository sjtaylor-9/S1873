// g++ CompareGammaCounts.cxx -O2 -std=c++17 `root-config --cflags --libs` -o CompareGammaCounts

#include <iostream>
#include <fstream>
#include <vector>
#include <utility>
#include <stdexcept>

// ROOT Headers
#include "TROOT.h"
#include "TFile.h"
#include "TTree.h"
#include "TCanvas.h"
#include "TH1F.h"

// Gamma Gates
std::vector<std::pair<double, double>> gates = {
    {6366.0, 6474.0},      // 3 sigma ---> 8.155 -> 1.745
    {4528.0, 4592.0},      // 3 sigma ---> 7.42  -> 2.866
    {1105.9, 1138.1},      // 3 sigma ---> 2.866 -> 1.745
    {1543.4, 1590.6},      // 3 sigma ---> 4.433 -> 1.745
    {3351.9, 3456.1},      // 3 sigma ---> 6.267 -> 2.866 and 6.271 -> 2.866 (3400 keV gamma and 3405 keV gamma)
    {5060.8, 5133.2}       // 2 sigma ---> 7.960 -> 2.866 and 7.982 -> 2.866 and 5.431 -> 350 (5093 keV gamma and 5115 keV gamma and 5080 keV gamma)
};

TFile* open_root_file(const std::string& filename) {
  TFile* file = TFile::Open(filename.c_str(), "READ");
  if (!file || file->IsZombie()) { 
      throw std::runtime_error("Failed to open input ROOT file: " + filename); 
  }
  return file;
}

void getPeakEntries(double lowE, double highE, TH1F* noGate, TH1F* inEMMA, TH1F* notInEMMA, TH1F* above5_2deg, std::ostream& out) {
  // All 4 histograms share the same binning, so finding bins on noGate works for all of them
  int lowBin  = noGate->FindBin(lowE);
  int highBin = noGate->FindBin(highE - 1e-6);

  double c_noGate    = noGate->Integral(lowBin, highBin);
  double c_inEMMA    = inEMMA->Integral(lowBin, highBin);
  double c_notInEMMA = notInEMMA->Integral(lowBin, highBin);
  double c_above5_2  = above5_2deg->Integral(lowBin, highBin);

  out << "Gate [" << lowE << ", " << highE << "] keV (bins " << lowBin << "-" << highBin << "):\n"
      << "  No gate:     " << c_noGate    << "\n"
      << "  theta < 4.2: " << c_inEMMA    << "\n"
      << "  theta > 4.2: " << c_notInEMMA << "\n"
      << "  theta > 5.2: " << c_above5_2  << "\n\n";
}

int main(int argc, char* argv[]) {
  if (argc < 3) {
      std::cerr << "Usage: " << argv[0] << " <input.root> <output.dat>\n";
      return 1;
  }

  std::string inputFileDir  = argv[1];
  std::string outputFileDir = argv[2];

  TFile   *inFile = open_root_file(inputFileDir);
  TCanvas *c1     = (TCanvas*)inFile->Get("c1");
  if (!c1) {
      printf("Error: Could not find TCanvas \"c1\" in the input file\n");
      return 1;
  }

  TH1F *h_noGate     = (TH1F*)c1->GetPrimitive("hdopE_addback_gated");
  TH1F *h_inEMMA     = (TH1F*)c1->GetPrimitive("hdopE_RecThetaInEMMAaccep");
  TH1F *h_aboveEMMA  = (TH1F*)c1->GetPrimitive("hdopE_RecThetaAboveEMMAaccep");
  TH1F *h_above5_2   = (TH1F*)c1->GetPrimitive("hdopE_RecThetaAbove5_2deg");

  if (!h_noGate || !h_inEMMA || !h_aboveEMMA || !h_above5_2) {
      std::cerr << "Error: One or more histograms could not be found in c1\n";
      return 1;
  }

  std::ofstream outFile(outputFileDir);
  if (!outFile) {
      std::cerr << "Error: Could not open output file " << outputFileDir << "\n";
      return 1;
  }

  for (const auto& [low, high] : gates) {
    getPeakEntries(low, high, h_noGate, h_inEMMA, h_aboveEMMA, h_above5_2, std::cout);
    getPeakEntries(low, high, h_noGate, h_inEMMA, h_aboveEMMA, h_above5_2, outFile);
  }

  inFile->Close();
  return 0;
}