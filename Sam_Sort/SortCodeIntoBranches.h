#ifndef SortCodeIntoBranches_h
#define SortCodeIntoBranches_h

#include <iostream>
#include <iomanip>
#include <vector>
#include <thread>
#include <mutex>
#include <string>

// ROOT
#include "TROOT.h"
#include "TStopwatch.h"
#include "TCutG.h"
#include "TH1.h"
#include "TF1.h"
#include "TGraph.h"
#include "TGraphErrors.h"
#include "TTree.h"
#include "TChain.h"
#include "TH2.h"
#include "TFile.h"
#include "TFileMerger.h"
#include "TDirectory.h"
#include "TList.h"
#include "TRandom.h"
#include "TSpectrum.h"
#include "TParserLibrary.h"
#include "TEnv.h"
#include "TObjString.h"

// GRSI
#include "TS3.h"
#include "TS3Hit.h"
#include "TTigress.h"
#include "TReaction.h"
#include "TChannel.h"
#include "TEmma.h"
#include "TSRIM.h"


//#include <ROOT/RDataFrame.hxx>
//#include <ROOT/RDFHelpers.hxx>
//#include <ROOT/RDF/RInterface.hxx>

//using namespace std;

//TList *tigList, *s3List, *tigtigList, *tigs3List, *emmaList, *icList, *emmas3List, *tigemmaList, *tgList, *bgList, *PIDgatedList, *PIDgatedListS3, *s3CrossSecList; 

//TCuts
TCutG *massGate, *siicGate;

TCutG *na22_cut,*ne22_cut, *mg22_cut;
TCutG *na22_cut_ic,*ne22_cut_ic;

class SortCode {

	public :
		SortCode(){;} 
		void SortData(const char*, const char*, const char*, const char*, const char*, int);
		void Initialise();

  private:
    double pi = TMath::Pi();

    /////////////////////
    //
    // Gates
    //
    ////////////////////
    //double tig_s3_T[2] = {};        // TIGRESS - S3 Timing. 
    double tig_tig_T[2] = {-100, 100};      // TIGRESS - TIGRESS Timing. 
    double tig_emma_T[2] = {450, 700};     // TIGRESS - EMMA Timing.
    double tig_emmasi_T[2] = {450, 700};   // TIGRESS - EMMA Si Timing.
    double tig_emmaic_T[2] = {450, 700};   // TIGRESS - EMMA IC Timing.
    double s3_emma_T[2] = {450, 750};       // S3 - EMMA Timing.
    
    double addE_thresh = 15.; // keV, addback energy threshold 
    
    double s3_x_offset = -3.0; // 2020 S3 x offset (mm) 
    double s3_y_offset = 0.2; // 2020 S3 y offset (mm)
    double s3_z_offset = 3.4; // 2020 S3 z offset (mm).

};
#endif

void SortCode::Initialise() {
/*
  std::cout << "Start initializations" << std::endl;
  std::cout << "Creating lists" << std::endl;

  tigList = new TList;
  s3List = new TList;
  tigtigList = new TList;
  tigs3List = new TList;
  emmaList = new TList;
  icList = new TList;
  emmas3List = new TList;
  tigemmaList = new TList;
  tgList = new TList;
  bgList = new TList;
  PIDgatedList = new TList;
  PIDgatedListS3 = new TList;
  s3CrossSecList = new TList;
*/
}

Int_t extractRunNumber(const std::string& filename) {
    size_t runPos = filename.find("Data_"); // location of "D" in Data_
    if (runPos == std::string::npos) return -1;

    size_t start = runPos + 5; // move to start of run number
    size_t end = filename.find('_', start);
    std::string runStr = filename.substr(start, end - start); // extract run number up to _
    return std::stoi(runStr);
}