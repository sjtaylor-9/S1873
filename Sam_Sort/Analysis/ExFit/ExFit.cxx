// g++ ExFit.cxx `root-config --cflags --libs` -o ExFit

#include <vector>
#include <string>
#include <sstream>
#include <cmath>

#include "TFile.h"
#include "TDirectory.h"
#include "TH1F.h"
#include "TCanvas.h"
#include "TF1.h"
#include "TLegend.h"
#include "TStyle.h"
#include "TMath.h"
#include "TString.h"
#include "TColor.h"

bool parseBool(const std::string& arg) {
    return (arg == "true" || arg == "TRUE" || arg == "1" || arg == "yes" || arg == "T" || arg == "t");
}

TFile* open_root_file(const std::string& filename) {
    TFile* file = TFile::Open(filename.c_str(), "READ");
    if (!file || file->IsZombie()) { 
        throw std::runtime_error("Failed to open input ROOT file: " + filename); 
    }
    return file;
}

TDirectory* open_root_dir(TFile* file, const std::string& dir_name) {
    TDirectory* dir = dynamic_cast<TDirectory*>(file->Get(dir_name.c_str()));
    if (!dir) { 
        throw std::runtime_error("Failed to open ROOT directory: " + dir_name); 
    }
    return dir;
}

TCanvas *plot_ex_spectrum(TH1F *ex_spectrum) {
    TCanvas *c = new TCanvas("Ex", "S3 excitation energy", 800, 600);
    ex_spectrum->Draw();
    ex_spectrum->GetXaxis()->SetTitle("Energy [MeV]");
    ex_spectrum->Rebin(12);  // Rebin the excitation energy to bin widths comparable to the excitation energy resolution (~120 keV)
    ex_spectrum->GetYaxis()->SetTitle("Counts / 120 keV");
    return c;
}

TF1* MultiGaus(
  const char* name,                     // Name to be used in the fit function
  Double_t xmin,                        // Minimum x value to fit from
  Double_t xmax,                        // Maximum x value to fit from
  const std::vector<Double_t> &means,   // Array of the mean energies in the populated states
  const std::vector<Double_t> &sigmas,  // Array of the sigma values for each populated state
  const std::vector<Double_t> &heights, // Array of the amplitudes of the individual Gaussians for each state
  Bool_t fixSigma = false,               // Boolean operator to determine if the fit attempt should fix the sigma or not
  Bool_t fixMean = false                // Boolean operator to determine if the fit attempt should fix the mean or not
  ) {

  Int_t nPeaks = means.size(); // Number of states to fit
  Int_t nParams = nPeaks*3; // Number of free parameters - 3 per Gaussian (Height, mean, sigma)

  TF1* fitFunc = new TF1(name, [nPeaks](double* x, double* p) {
    // p[3i]     = sigma of peak i
    // p[3i+1]   = height of peak i
    // p[3i+2]   = mean of peak i
    Double_t sum = 0.0;
    for (Int_t i = 0; i < nPeaks; i++) {
      sum += p[3*i + 1] * TMath::Gaus(x[0], p[3*i + 2], p[3*i]);
    }
    return sum;
  }, 
  xmin, xmax, nParams);

  fitFunc->SetNpx(1000); // Sets the number of points used to evaluate the TF1 function object (default is 100)

  for (Int_t i = 0; i < nPeaks; i++) {
    fitFunc->SetParName(  i*3,  ("Sigma_" + std::to_string(i)).c_str() );
    if(fixSigma) fitFunc->FixParameter(i*3, sigmas[i]);
    else{
      fitFunc->SetParameter(i*3, sigmas[i]); // Sigma
      fitFunc->SetParLimits(i*3, 0.07, 0.170); // Sigma range is +-50 keV of experimental resolution
    }
    fitFunc->SetParName(  i*3 + 1, ("Height_" + std::to_string(i)).c_str() );
    fitFunc->SetParameter(i*3 + 1, heights[i]);
    fitFunc->SetParLimits(i*3 + 1, 0, heights[i]*1.2); // Amplitude range is from 0 to 20% greater than the initial guess
    
    fitFunc->SetParName(i*3 + 2, ("Mean_"   + std::to_string(i)).c_str() );
    if(fixMean) fitFunc->FixParameter(i*3 + 2, means[i]);  
    else{
      fitFunc->SetParameter(i*3 + 2, means[i]);
      fitFunc->SetParLimits(i*3 + 2, means[i]-0.010, means[i]+0.010); // Mean range is +- 10 keV of the nominal value
    }
  } // end of loop over all the states

  return fitFunc;
}

TF1* create_Ex_fit_func(TH1F *h_ex, std::string histName, std::vector<double> state_list, bool fixMean_bool, bool fixSigma_bool) {

    double ex_res = 0.12; // Resolution in Ex spectrum is ~120 keV
    std::vector<double> sigmas(state_list.size(), ex_res);

    // Fit range definition
    // Only want to the fit the excitation energy spectrum in the region of defined populated states.
    // So +- 3 sigma of highest and lowest populated state
    double fit_min = *std::min_element(state_list.begin(), state_list.end())
                    - 3.0 * ex_res;
    double fit_max = *std::max_element(state_list.begin(), state_list.end())
                    + 3.0 * ex_res;
    std::cout << "Fit range: "
              << fit_min << " - " << fit_max << " MeV"
              << std::endl;
    
    std::vector<double> counts;
    for (int i = 0; i < state_list.size(); ++i) {
        int bin = h_ex->FindBin(state_list[i]);
        double bin_content = h_ex->GetBinContent(bin);
        counts.push_back(static_cast<int>(bin_content)); // Appends the value to the counts array
    }

    const char* c_histName = histName.c_str();
    TF1 *MultiGausFitFunc = MultiGaus(
        c_histName,
        fit_min,
        fit_max,
        state_list,
        sigmas,
        counts,
        fixSigma_bool,
        fixMean_bool
    );

    return MultiGausFitFunc;
}

void plot_fit(TF1* function, TH1F* ex_spectrum, TCanvas* canvas, std::vector<double>stateList, std::string outfileName) {
    ex_spectrum->Fit(function, "R"); // Fit the excitation energy spectrum
    // Line style of fit function
    function->SetLineColor(kRed);
    function->SetLineWidth(3);
    function->Draw("same");

    // Creates the legend
    TLegend *leg = new TLegend(0.60, 0.60, 0.88, 0.88);
    leg->AddEntry(ex_spectrum, "Excitation spectrum", "l");
    leg->AddEntry(function, "Total fit", "l");

    // Draws on the individual Gaussian components of the multi Gaussian function
    gStyle->SetPalette(kRainBow);
    int n_colors = gStyle->GetNumberOfColors();
    double xmin, xmax;
    function->GetRange(xmin, xmax); // Extract fit range limits
    for (int i = 0; i < stateList.size(); ++i) {
        // Sample distinct color from palette for peak 'i'
        int color_idx = gStyle->GetColorPalette(i * n_colors / stateList.size());

        // Create individual Gaussian TF1
        double sigma  = function->GetParameter(i * 3);     // p[3i]
        double height = function->GetParameter(i * 3 + 1); // p[3i+1]
        double mean   = function->GetParameter(i * 3 + 2); // p[3i+2]
        TF1* single_gaus = new TF1(Form("gaus_%zu", i), "[0]*exp(-0.5*((x-[1])/[2])^2)", xmin, xmax);
        single_gaus->SetParameter(0, height);
        single_gaus->SetParameter(1, mean);
        single_gaus->SetParameter(2, sigma);

        single_gaus->SetLineColor(color_idx);
        single_gaus->SetLineWidth(2);
        single_gaus->SetLineStyle(2); 

        single_gaus->Draw("SAME");

        // Draw component over the histogram
        single_gaus->Draw("same");
        leg->AddEntry(
            single_gaus,
            Form("E_{x} = %.3f MeV", stateList[i]),
            "l"
        );
    } // end of loop drawing individual components

    leg->Draw();

    canvas->Update();
    canvas->SaveAs(Form("%s.pdf", outfileName.c_str()));
    canvas->SaveAs(Form("%s.root", outfileName.c_str()));
    return;
}



int main(int argc, char* argv[]) {
    gStyle->SetOptStat(0);

    std::string inputFile_name = argv[1];
    std::string hist_name = argv[2];
    std::string outputFile = argv[3];
    // Parse comma-separated list of values from argv[2]
    std::vector<double> populated_states;
    std::stringstream ss(argv[4]);
    std::string token;
    while (std::getline(ss, token, ',')) {
        if (!token.empty()) {
            populated_states.push_back(std::stod(token));
        }
    }
    std::cout << "List of populated states used to fit the excitation energy spectrum: ";
    for (double state : populated_states) {
    std::cout << state << " ";
    }
    std::cout << std::endl;

    // Determines if mean and sigma are fixed
    bool fix_sigma = parseBool(argv[5]);
    bool fix_mean = parseBool(argv[6]);
    
    TFile *inputFile = open_root_file(inputFile_name);
    TDirectory *inputDir = open_root_dir(inputFile, "SamPlots");

    TH1F *h_excite = (TH1F*)inputDir->Get(hist_name.c_str());
    if (!h_excite) {
        printf("Error: Could not find histogram of excitation energy spectrum\n");
        return 0;
    }

    TCanvas *c1 = plot_ex_spectrum(h_excite);
    TF1* fitFunction = create_Ex_fit_func(h_excite, hist_name, populated_states, fix_mean, fix_sigma);
    plot_fit(fitFunction, h_excite, c1, populated_states, outputFile);


    return 0;
}





