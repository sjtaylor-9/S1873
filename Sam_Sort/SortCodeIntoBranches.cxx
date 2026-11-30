// g++ SortCodeIntoBranches.cxx -std=c++0x -I$GRSISYS/include -L$GRSISYS/lib `grsi-config --cflags --all-libs --GRSIData-libs` -I$GRSISYS/GRSIData/include -L$GRSISYS/GRSIData/lib `root-config --cflags --libs` -lTTigress -lTEmma -lTS3 -o SortDataIntoBranches

// S1873
// S. Taylor
// 28/11/2026 
// Taken from the S2223 analysis by T. Chillery
// Multithreading and storing branches for dynamically making histograms afterwards

#define Sortcodeintobranches_cxx
#include "SortCodeIntoBranches.h"

Double_t r2d = TMath::RadToDeg();
Double_t d2r = TMath::DegToRad();
bool BGtofGate(Double_t Time){
  if ((Time < 0 && Time > -3000) || (Time < 4000 && Time > 1000)){ // Random ToF gate. Change !!!
    return true; 
  }
  else{
    return false;
  }
}

bool gate1D(Double_t value, Double_t min, Double_t max){
  if (min < value && value < max){
    return true;
  }
  else{
    return false;
  }
}

//bool suppTig = false;
//bool suppAdd = false;
// bool s3EnergyDiff = false; //this is for comparing s3 ring vs sector energy differences
// bool siicCut = false;      //checking if Si/ic is within the cut we loaded for it

void SortCode::SortData(char const * afile, char const * calfile, char const * outfile, char const * s3dl = "NULL", char const * cutfile = "NULL", int nThreads = 1){

  Initialise();
  Bool_t onlyEmmaGate = true; // if true, only save data to branch file where there was any EMMA trigger 

  gInterpreter->GenerateDictionary("vector<Float_t>","vector");

  // Enable multithreading
  // From S2223: analysis:  run 60831_000 sorts with 1 thread = 5:18, 4 threads = 3:43, 8 threads = 2:28 min:sec
  // Perhaps due to the relatively simple operations here vs high overhead of multithreading
  // RDataFrame could improve?
  if(nThreads > 1){ 
  //  ROOT::EnableImplicitMT(nThreads); 
    ROOT::EnableThreadSafety(); 	
  }

  TFile *analysisfile = new TFile(afile, "READ"); // Opens Analysis Trees
  if (!analysisfile->IsOpen()){
    printf("Opening file %s failed, aborting\n", afile);
    return;
  }

  printf("File %s opened\n", afile);
  TChain *AnalysisTree = (TChain*)analysisfile->Get("AnalysisTree");
  long analentries = AnalysisTree->GetEntries();
  const char *testval = "NULL";

  // Strip ".root" from the filename (if it ends with ".root")
  std::string baseOutFile(outfile);
  if (baseOutFile.size() >= 5 && baseOutFile.substr(baseOutFile.size() - 5) == ".root") {
    baseOutFile = baseOutFile.substr(0, baseOutFile.size() - 5);
  }
  Int_t runN = extractRunNumber(baseOutFile); // Calls function from header file and finds the run number from the output file name in form Data_XXXXX_XXX

  int entriesPerThread = analentries / nThreads;
  std::mutex treeMutex;
  std::mutex outMutex;
  std::mutex coutMutex;
  std::mutex counterMutex;
  std::vector<std::thread> threads;

  // ==================== SRIM energy loss analysis ==================== //
  TSRIM * srim_17oC = new TSRIM;
  srim_17oC->ReadEnergyLossFile("O17_in_C.txt"); // Eloss in Carbon
  TSRIM * srim_17oLiF = new TSRIM;
  srim_17oLiF->ReadEnergyLossFile("O17_in_LiF.txt"); // Eloss in LiF
  //double EBeam = 4.0 * 16.9991315; // 4 MeV/u O-17 beam => 68 MeV
  double EBeam = 68.0;
  printf("Beam energy: %f MeV\n", EBeam);
  printf("Target characteristics: 0.39 \u03BCm LiF + 0.14 \u03BCm Carbon\n");
  // Adjust beam energy for middle of the target based on 17O through LiF.
  double targetThicknessugcm2 = 100.;       // approximately 100 ug/cm2 LiF targets
  double targetThicknessum = 0.39;          // 100 ug/cm2 LiF are approx 0.39 um thick.
  EBeam = srim_17oLiF->GetAdjustedEnergy(EBeam*1000,targetThicknessum/2.0,0.001)/1000.;
  // *1000 and /1000 convert from MeV to keV and back. we use /2.0 to get the beam energy in the middle of the target. 0.001 is the integration step size
  printf("Beam energy at the centre of the target: %f MeV\n", EBeam);

  // Triton energy loss in the silicon dead layer on the S3  
  TSRIM * srim_3H_in_Si = new TSRIM;
  srim_3H_in_Si->ReadEnergyLossFile("Triton_in_Si.txt"); // Eloss of triton in silicon
  // S3 dead layer thicknesses for each triple alpha calibration data set
  double s3DL = 0.0; // must declare s3DL outside of the scope  
  if (strcmp(s3dl, "Dec2019") == 0) { 	// strcmp is used to compare contents of a string
	s3DL = 0.694; // um +- 0.113 um
  } else if (strcmp(s3dl, "Nov2020_20V") == 0) {
	s3DL = 0.692; // um +- 131 um
  } else if (strcmp(s3dl, "Nov2020_40V") == 0) {
	s3DL = 0.748; // um +- 0.111 um
  } else {
	printf("The argument supplying the S3 dead layer thickness was not provided or was incorrect\n");
	return;
  }
  printf("Using S3 dead layer = %f um\n", s3DL);

  // Triton energy loss in front-half of target
  TSRIM * srim_3H_in_LiF = new TSRIM;
  srim_3H_in_LiF->ReadEnergyLossFile("Triton_in_LiF.txt");
  // =================================================================== //

  printf("Reading calibration file: %s\n", calfile);
  TChannel::ReadCalFile(calfile); // Read calibration file

  /*std::cout << "TIGRESS positions: " << std::endl;
  for(int det=1;det<17;det++){
    for(int cry=0;cry<4;cry++){
      TVector3 pos = tigress->GetPosition(det, cry, 0, 110., false);
      std::cout << "det: " << det << ", cry: " << cry << ", position: [ " << pos.x() << " " << pos.y() << " " << pos.z() << " ]" << std::endl;
    }
  }*/
 
	int	tig_emma_counter = 0; 
	int	tig_counter = 0;
    int s3_counter = 0;
	int emma_counter = 0;
	int	ssb_counter = 0;

  std::cout << "Sorting analysis events..." << std::endl;

  for(int t = 0; t < nThreads; ++t){
    int start = t * entriesPerThread;
    int end = (t == nThreads - 1) ? analentries : start + entriesPerThread; // Ensures we use all entries even if nEntries not perfectly divisible by nThreads

    threads.emplace_back([=, &coutMutex, &counterMutex, &tig_counter, &s3_counter, &emma_counter, &tig_emma_counter, &ssb_counter, &runN](){

      TFile infile(afile, "READ"); // Opens a local thread instance of infile - Analysis Trees
      TTree *tree = (TTree*)infile.Get("AnalysisTree");
      
      if (t == 0){
      std::lock_guard<std::mutex> lock(coutMutex);
      printf("Cuts Loaded from %s \n", cutfile);
      }
      TFile *cutFile = new TFile(cutfile, "READ");
      // cuts on EMMA IC vs IC+Silicon
      TCutG *Neon_Gate = (TCutG *)cutFile->Get("neon_cut_sam");
      TCutG *Fluorine_Gate = (TCutG *)cutFile->Get("fluorine_cut");		

      // TReaction arguments: "beam", "target", "light ejectile", "heavy recoil", beam energy in MeV, excitation energy in MeV, flag true if inverse kinematics
      // TReaction uses M1(M0,M2)M3
      TReaction *reac = new TReaction("o17", "li7", "h3", "ne21", EBeam, 0, true);  // Reaction definition (17O(7Li,t)21Ne)
      if(t==0) reac->Print();
      TReaction *reac_17O_Scattering = new TReaction("17O", "7Li", "7Li", "17O", EBeam, 0, true); // Reaction defintion (17O(7Li,7Li)17O)

      // Checks for branches and sets pointers
      TEmma *emma = 0;          // Set EMMA hits
      if (tree->FindBranch("TEmma")) tree->SetBranchAddress("TEmma", &emma);
      else std::cout << "Branch 'TEmma' not found! TEmma variable is NULL pointer" << std::endl;
    
      TTigress *tigress = 0;   // Set TIGRESS hits    
      if (tree->FindBranch("TTigress")) tree->SetBranchAddress("TTigress", &tigress);
      else std::cout << "Branch 'TTigress' not found! TTigress variable is NULL pointer" << std::endl;
    
      TS3 *s3 = 0;             // Set S3 hits
      if (tree->FindBranch("TS3")) tree->SetBranchAddress("TS3", &s3);
      else std::cout << "Branch 'TS3' not found! TS3 variable is NULL pointer" << std::endl;
      
      if(s3){
        s3->SetFrontBackTime(320);          // ring and sector times within (value / 1.6ns) of each other  500/1.6 = 312.5 ns 
        //s3->SetFrontBackTOffset(25);        // +25ns
        s3->SetFrontBackEnergy(0.85); // scaling factor, e.g. 0.85 means check ring and sector energies are within 15% of each other
        // s3->UseFrontBackEAbs(true); // true = Use absolute Front-Back Energy Difference
        // s3->SetFrontBackEnergyAbs(400.); // Selected from beam data
        // s3->SetFrontBackEOffset(-200.); // -(-200keV) = +200keV
        s3->SetMultiHit();
      }

      // S3 detector rotation
      double s3_phi_offset = 90.0*TMath::Pi()/180.; // detector rotated 90 deg in chamber
      s3_phi_offset -= TMath::Pi()/16.; // GRSISort seems to rotate incorrectly by 1 sector width

      double beta_vel, Beta, thetalab;
      double exc, excDLCor, excDLTarCor;
      double ekin, ekinDLCor, ekinDLTarCor;
      double recoiltheta, thetacm, rekin;

      int local_tig_counter = 0;
      int local_s3_counter = 0;
      int local_emma_counter = 0;
      int local_tig_emma_counter = 0;
      int local_ssb_counter = 0;

      // thread local vectors we'll fill for the output branches
      // Run info
      Int_t localRunN;

      // PID gates
      Bool_t NeGate;
      Bool_t FGate;

      // TIGRESS (singles)
      std::vector<Float_t> tigThetaNoEm;
      std::vector<Float_t> addDoppRawNoEm;
      std::vector<Float_t> addANumNoEm;
      std::vector<Float_t> addTimeNoEm;

      // S3 (singles)
      std::vector<Float_t> s3ENoEm;
      std::vector<Float_t> s3PixRingNoEm;
      std::vector<Float_t> s3PixSectNoEm;
      std::vector<Float_t> s3TimeNoEm;

      // TIGRESS - S3
      std::vector<Float_t> tigS3TofNoEm;

      // =================== For these branches EMMA has triggered =================== //
      // TIGRESS (EMMA)
      std::vector<Float_t> tigTheta;
      std::vector<Float_t> addDoppRaw;
      std::vector<Float_t> addANum;
      std::vector<Float_t> addTime;
      Float_t addDoppSum;

      // S3 (EMMA)
      std::vector<Float_t> ringE;
      std::vector<Float_t> ringNum;
      std::vector<Float_t> ringTime;
      std::vector<Float_t> sectorE;
      std::vector<Float_t> sectorNum;
      std::vector<Float_t> sectorTime;
      UInt_t ringSecSingle;
      std::vector<Float_t> ringSectEDiff;
      std::vector<Float_t> ringSectTDiff;
      std::vector<Float_t> s3E;
      std::vector<Float_t> s3EDLCor;
      std::vector<Float_t> s3EDLTarCor;
      std::vector<Float_t> s3EDiff;
      std::vector<Float_t> s3TDiff;
      std::vector<Float_t> s3X;
      std::vector<Float_t> s3Y;
      std::vector<Float_t> s3Z;
      std::vector<Float_t> s3XSmear;
      std::vector<Float_t> s3YSmear;
      std::vector<Float_t> s3PixRing;
      std::vector<Float_t> s3PixSect;
      std::vector<Float_t> s3Theta;
      std::vector<Float_t> s3ThetaCm;
      std::vector<Float_t> s3Time;
      std::vector<Float_t> excE;
      std::vector<Float_t> excEDLCor;
      std::vector<Float_t> excEDLTarCor;
      std::vector<Float_t> s3RecPhi;
      std::vector<Float_t> s3RecKin;
      std::vector<Float_t> s3RecVang;
      std::vector<Float_t> s3RecHang;      
      std::vector<Float_t> s3RecTheta;

      // TIGRESS - S3 (EMMA)
      std::vector<Float_t> tigDopp;
      std::vector<Float_t> addDopp;
      std::vector<Float_t> addDopp_S3;
      Float_t addDoppSum_S3;
      std::vector<Float_t> tigS3Tof;

      // EMMA (incl SSB)
      std::vector<Float_t> pgacXPos;
      std::vector<Float_t> pgacYPos;
      std::vector<Float_t> fpSiE;
      std::vector<Float_t> ssbDet;
      std::vector<Float_t> ssbE;
      std::vector<Float_t> ssbTime;
      std::vector<Float_t> ssbEmICTof;
      std::vector<Float_t> ssbEmSiTof;
      std::vector<Float_t> ssbEmTrigTof;
      Float_t icESum;
      std::vector<Float_t> icTime;
      std::vector<Float_t> emTime;
      std::vector<Float_t> emTrigTime;
      std::vector<Float_t> emTrigEnergy;
      std::vector<Float_t> tDE;
      std::vector<Float_t> anodeTime;
      std::vector<Float_t> fpSiTime; 

      // TIGRESS - EMMA
      std::vector<Float_t> tigEmTof;
      std::vector<Float_t> tigEmICTof;
      std::vector<Float_t> tigEmSiTof;
      std::vector<Float_t> tigEmAnodeTof;
      std::vector<Float_t> tigEmTrigTof;

      // S3 - EMMA
      std::vector<Float_t> s3EmTof;
      std::vector<Float_t> s3EmICTof;
      std::vector<Float_t> s3EmSiTof;
      std::vector<Float_t> s3EmAnodeTof;
      std::vector<Float_t> s3EmTrigTof;

      // EMMA - TIGRESS - S3 - timing gates
      std::vector<Float_t> s3E_TigS3Emma;
      std::vector<Float_t> thetaCm_TigS3Emma;
      std::vector<Float_t> addDopp_TigS3Emma;
      Float_t addDoppSum_TigS3Emma;

      std::string threadFileName = Form("%s_thread_%d.root", baseOutFile.c_str(), t);

      TFile *fout = new TFile(threadFileName.c_str(), "RECREATE"); 
      TTree *tout = new TTree("Data", "branch data");

      // Run info
      tout->Branch("runN", &localRunN);
      if(onlyEmmaGate==false){
        // TIGRESS (singles)
        tout->Branch("tigThetaNoEm",&tigThetaNoEm);
        tout->Branch("addDoppRawNoEm",&addDoppRawNoEm);
        tout->Branch("addANumNoEm",&addANumNoEm);
        tout->Branch("addTimeNoEm",&addTimeNoEm);

        // S3 (singles)
        tout->Branch("s3ENoEm",&s3ENoEm);
        tout->Branch("s3PixRingNoEm",&s3PixRingNoEm);
        tout->Branch("s3PixSectNoEm",&s3PixSectNoEm);
        tout->Branch("s3TimeNoEm",&s3TimeNoEm);

        // TIGRESS - S3
        tout->Branch("tigS3TofNoEm",&tigS3TofNoEm);
      }

      // ================ for following branches EMMA has triggered ================ //
      // PID gate flags
      tout->Branch("NeGate", &NeGate);
      tout->Branch("FGate", &FGate);

      // TIGRESS (EMMMA)
      tout->Branch("tigTheta", &tigTheta);
      tout->Branch("addDoppRaw", &addDoppRaw); // keV
      tout->Branch("addANum", &addANum);
      tout->Branch("addTime", &addTime); // s
      tout->Branch("addDoppSum", &addDoppSum);
      
      // S3 (EMMMA)
      tout->Branch("ringE", &ringE);
      tout->Branch("ringNum", &ringNum);
      tout->Branch("ringTime", &ringTime);
      tout->Branch("sectorE", &sectorE);
      tout->Branch("sectorNum", &sectorNum);
      tout->Branch("sectorTime", &sectorTime);
      tout->Branch("ringSecSingle", &ringSecSingle);
      tout->Branch("ringSectEDiff", &ringSectEDiff);
      tout->Branch("ringSectTDiff", &ringSectTDiff);
      tout->Branch("s3E", &s3E);
      tout->Branch("s3EDLCor", &s3EDLCor);
      tout->Branch("s3EDLTarCor", &s3EDLTarCor);
      tout->Branch("s3EDiff", &s3EDiff);
      tout->Branch("s3TDiff", &s3TDiff);
      tout->Branch("s3X", &s3X);
      tout->Branch("s3Y", &s3Y);
      tout->Branch("s3Z", &s3Z);
      tout->Branch("s3XSmear", &s3XSmear);
      tout->Branch("s3YSmear", &s3YSmear);
      tout->Branch("s3PixRing", &s3PixRing);
      tout->Branch("s3PixSect", &s3PixSect);
      tout->Branch("s3Theta", &s3Theta);
      tout->Branch("s3ThetaCm", &s3ThetaCm);
      tout->Branch("s3Time", &s3Time);
      tout->Branch("excE", &excE);
      tout->Branch("excEDLCor", &excDLCor);
      tout->Branch("excEDLTarCor", &excEDLTarCor);
      tout->Branch("s3RecPhi", &s3RecPhi);
      tout->Branch("s3RecKin", &s3RecKin);
      tout->Branch("s3RecVang", &s3RecVang);
      tout->Branch("s3RecHang", &s3RecHang);
      tout->Branch("s3RecTheta", &s3RecTheta);
    
      // TIGRESS - S3 (EMMMA)
      tout->Branch("tigDopp", &tigDopp); // keV
      tout->Branch("addDopp", &addDopp); // keV
      tout->Branch("addDopp_S3", &addDopp_S3);
      tout->Branch("addDoppSum_S3", &addDoppSum_S3);
      tout->Branch("tigS3Tof", &tigS3Tof);

      // EMMA (incl. SSB)
      tout->Branch("pgacXPos", &pgacXPos);
      tout->Branch("pgacYPos", &pgacYPos);
      tout->Branch("fpSiE", &fpSiE);
      tout->Branch("ssbDet", &ssbDet);
      tout->Branch("ssbE", &ssbE);
      tout->Branch("ssbTime", &ssbTime);
      tout->Branch("ssbEmICTof", &ssbEmICTof);
      tout->Branch("ssbEmSiTof", &ssbEmSiTof);
      tout->Branch("ssbEmTrigTof", &ssbEmTrigTof);
      tout->Branch("icESum", &icESum);
      tout->Branch("icTime", &icTime);
      tout->Branch("emTime", &emTime);
      tout->Branch("emTrigTime", &emTrigTime);
      tout->Branch("emTrigEnergy", &emTrigEnergy);
      tout->Branch("tDE", &tDE);
      tout->Branch("anodeTime", &anodeTime);
      tout->Branch("fpSiTime", &fpSiTime);

      // TIGRESS - EMMA
      tout->Branch("tigEmTof", &tigEmTof);
      tout->Branch("tigEmICTof", &tigEmICTof);
      tout->Branch("tigEmSiTof", &tigEmSiTof);
      tout->Branch("tigEmAnodeTof", &tigEmAnodeTof);
      tout->Branch("tigEmTrigTof", &tigEmTrigTof);

      // S3 - EMMA
      tout->Branch("s3EmTof", &s3EmTof);
      tout->Branch("s3EmICTof", &s3EmICTof);
      tout->Branch("s3EmSiTof", &s3EmSiTof);
      tout->Branch("s3EmAnodeTof", &s3EmAnodeTof);
      tout->Branch("s3EmTrigTof", &s3EmTrigTof);

      // EMMA - TIGRESS - S3 - timing gates
      tout->Branch("s3E_TigS3Emma_21Ne", &s3E_TigS3Emma);
      tout->Branch("thetaCm_TigS3Emma_21Ne", &thetaCm_TigS3Emma);
      tout->Branch("addDopp_TigS3Emma", &addDopp_TigS3Emma);
      tout->Branch("addDoppSum_TigS3Emma", &addDoppSum_TigS3Emma);

      //
      // entry loop start
      //
      for (int jentry = start; jentry < end; jentry++){

        if (t == 0 && jentry % 100000 == 0){
          std::lock_guard<std::mutex> lock(coutMutex);
          std::cerr << setiosflags(std::ios::fixed) << "Thread " << t << " Entry " << jentry << " of " << end << ", " << 100 * jentry / end << "% complete" << "\r" << std::flush;
        }
        
        tree->GetEntry(jentry);

        TEmmaHit *em_hit, *ic_hit, *si_hit, *ssb_hit, *trigger_hit, *anode_hit;
        TTigressHit *tig_hit, *add_hit, *add_hit2;
        TS3Hit *ring_hit, *sector_hit, *s3hit;
        TVector3 s3pos, s3posSmear, recoil_vec;

        Bool_t hasData = false; // If we dont fill any vector, dont fill the tree this entry
        bool suppTig = false;
        bool suppAdd = false;
        localRunN = runN;
        NeGate = false;
        FGate = false; 
        
        // Clear thread-local vectors
        if(onlyEmmaGate==false){
          // TIGRESS (singles)
          tigThetaNoEm.clear();
          addDoppRawNoEm.clear();
          addANumNoEm.clear();
          addTimeNoEm.clear();

          // S3 (singles)
          s3ENoEm.clear();
          s3PixRingNoEm.clear();
          s3PixSectNoEm.clear();
          s3TimeNoEm.clear();

          // TIGRESS - S3
          tigS3TofNoEm.clear();
        }

        // ================= All of following have condition that EMMA triggered ================= //
        
        // TIGRESS
        tigTheta.clear();
        addDoppRaw.clear();
        addANum.clear();
        addTime.clear();
        // S3
        ringE.clear();
        ringNum.clear();
        ringTime.clear();
        sectorE.clear();
        sectorNum.clear();
        sectorTime.clear();
        ringSecSingle = 0;
        ringSectEDiff.clear();
        ringSectTDiff.clear();
        s3E.clear();
        s3EDLCor.clear();
        s3EDLTarCor.clear();
        s3EDiff.clear();
        s3TDiff.clear();
        s3X.clear();
        s3Y.clear();
        s3Z.clear();
        s3XSmear.clear();
        s3YSmear.clear();
        s3PixRing.clear();
        s3PixSect.clear();
        s3Theta.clear(); s3ThetaCm.clear();
        s3Time.clear();
        excE.clear();
        excEDLCor.clear();
        excEDLTarCor.clear();
        s3RecPhi.clear();
        s3RecKin.clear();
        s3RecVang.clear();
        s3RecHang.clear();
        s3RecTheta.clear();
        // TIGRESS-S3
        tigDopp.clear();
        addDopp.clear();
        addDoppSum = 0.;
        addDopp_S3.clear();
        addDoppSum_S3 = 0.;
        tigS3Tof.clear();
        // EMMA
        pgacXPos.clear();
        pgacYPos.clear();
        fpSiE.clear();
        ssbDet.clear();
        ssbE.clear();
        ssbTime.clear();
        ssbEmICTof.clear();
        ssbEmSiTof.clear();
        ssbEmTrigTof.clear();
        icESum = 0;
        icTime.clear();
        emTime.clear();
        emTrigTime.clear();
        emTrigEnergy.clear();
        tDE.clear();
        anodeTime.clear();
        fpSiTime.clear();
        // TIGRESS - EMMA
        tigEmTof.clear();
        tigEmICTof.clear();
        tigEmSiTof.clear();
        tigEmAnodeTof.clear();
        tigEmTrigTof.clear();
        // S3 - EMMA
        s3EmTof.clear();
        s3EmICTof.clear();
        s3EmSiTof.clear();
        s3EmAnodeTof.clear();
        s3EmTrigTof.clear();
        // EMMA - TIGRESS - S3 - timing gated
        s3E_TigS3Emma.clear();
        thetaCm_TigS3Emma.clear();
        addDopp_TigS3Emma.clear();
        addDoppSum_TigS3Emma = 0.;

        //reset the exc energy
	    exc = -100, excDLCor = -100., excDLTarCor = -100.; // that way we don't accidentally fill things with the previous exc energy
        reac->SetExcEnergy(0);
        reac_17O_Scattering->SetExcEnergy(0);

        if(emma){ 
          if(emma->GetICMultiplicity() > 0){ 
            local_emma_counter++;
          } // end of check if EMMA IC multiplicity > 0 (i.e. is there a hit in EMMA IC)
        } // end of loop check if EMMA hit
		if(tigress){
		  if(tigress->GetMultiplicity() > 0){
            local_tig_counter++;
          } // end of check if TIGRESS multiplicity > 0 (i.e. is there a hit in TIGRESS)
        } // end of check if TIGRESS hit
        if(s3){
          if(s3->GetPixelMultiplicity() > 0){
            local_s3_counter++;
          } // end of check if S3 pixel multiplicity > 0 (i.e. is there a hit in an S3 pixel)
        } // end of check if S3 hit
		if(tigress && emma){
		  if(tigress->GetMultiplicity()>0 && emma->GetICMultiplicity()>0){
		    local_tig_emma_counter++;
		  } // end of check if TIGRESS hit multi > 0 and EMMA IC hit multi > 0
		} // end of check if hit in EMMA and TIGRESS  
        
        if(onlyEmmaGate==false){        // Triggered when also looking at events which don't trigger EMMA
          if(tigress){ // start tigress singles
            for (int tigIndex = 0; tigIndex < tigress->GetMultiplicity(); tigIndex++){
              tig_hit = tigress->GetTigressHit(tigIndex);
              if(tig_hit != NULL){
                suppTig = tig_hit->BGOFired();
                if (!suppTig){
                  hasData = true;
                  tigThetaNoEm.push_back(tig_hit->GetPosition().Theta() * r2d);
                }
              }
            }
            for (int tigIndex = 0; tigIndex < tigress->GetAddbackMultiplicity(); tigIndex++){
              add_hit = tigress->GetAddbackHit(tigIndex);
              suppAdd = add_hit->BGOFired();
              if (!suppAdd){ // no BGO hit
                hasData = true;
                addDoppRawNoEm.push_back(add_hit->GetDoppler(Beta, & recoil_vec));
                addANumNoEm.push_back(add_hit->GetArrayNumber());
                addTimeNoEm.push_back(add_hit->GetTime()/pow(10,9));
              }
            }
          }

          if(s3){ // start S3 singles
            for (int s3index = 0; s3index < s3->GetPixelMultiplicity(); s3index++){ // start S3 Pixel multi 
              s3hit = s3->GetPixelHit(s3index);
              hasData = true;
              s3ENoEm.push_back(s3hit->GetEnergy());
              s3PixRingNoEm.push_back(s3hit->GetRing());
              s3PixSectNoEm.push_back(s3hit->GetSector());
              s3TimeNoEm.push_back(s3hit->GetTime()/pow(10,9));

              if(tigress){ // start S3 - TIGRESS (no EMMA)
                for (int tigIndex = 0; tigIndex < tigress->GetAddbackMultiplicity(); tigIndex++){
                  add_hit = tigress->GetAddbackHit(tigIndex);
                  suppAdd = add_hit->BGOFired();
                  if (!suppAdd){ // no BGO hit
                    tigS3TofNoEm.push_back(add_hit->GetTime() - s3hit->GetTime());
                  }
                }
              }
            }
          }
        }

        if(emma){ // EMMA triggered  
          for (int i = 0; i < emma->GetSSBMultiplicity(); i++){ // Get SSB hits
            local_ssb_counter++;
            ssb_hit = emma->GetSSBHit(i);
            ssbDet.push_back(ssb_hit->GetDetector());
            ssbE.push_back(ssb_hit->GetEnergy());
            ssbTime.push_back(ssb_hit->GetTime()/pow(10,9));
            hasData = true; // We'll store branch info to the Data_#####.root file for this event

            for (int j = 0; j < emma->GetICMultiplicity(); j++){ // SSB - IC TOF
              ic_hit = emma->GetICHit(j);
              ssbEmICTof.push_back(ssb_hit->GetTime() - ic_hit->GetTime());
            }
            for (int k = 0; k < emma->GetSiMultiplicity(); k++){ // SSB - EM Si TOF
              si_hit = emma->GetSiHit(k);
              ssbEmSiTof.push_back(ssb_hit->GetTime() - si_hit->GetTime());
            }
            for (int k = 0; k < emma->GetTriggerMultiplicity(); k++) { // SSB - Em Trig TOF
              trigger_hit = emma->GetTriggerHit(k); // EMMA trigger (sent to TIGRESS DAQ)
              ssbEmTrigTof.push_back(ssb_hit->GetTime() - trigger_hit->GetTime());
            }
          } // end of loop over SSB hits
          //std::cout<<"Got EMMA SSB stuff"<<std::endl;
          for (int i = 0; i < emma->GetTdcMultiplicity(); i++) {
	          anode_hit = emma->GetTdcHit(i); 
            anodeTime.push_back(anode_hit->GetTime()/pow(10,9));
            hasData = true; // We'll store branch info to the Data_#####.root file for this event
            if (tigress){ // start tigress - EMMA (inside Em Anode loop)
              for (int tigIndex = 0; tigIndex < tigress->GetAddbackMultiplicity(); tigIndex++){
                add_hit = tigress->GetAddbackHit(tigIndex);
                suppAdd = add_hit->BGOFired();
                if (!suppAdd){
                  tigEmAnodeTof.push_back(add_hit->GetTime() - anode_hit->GetTime());
                }
              }
            } // end if tigress
            if (s3){ // start S3 - EMMA (inside Em Anode loop)
              for (int s3index = 0; s3index < s3->GetPixelMultiplicity(); s3index++){ // start S3 Pixel multi 
                s3hit = s3->GetPixelHit(s3index);
                s3EmAnodeTof.push_back(s3hit->GetTime() - anode_hit->GetTime());
              }
            } // end if s3
          }
          for (int i = 0; i < emma->GetTriggerMultiplicity(); i++) {
            trigger_hit = emma->GetTriggerHit(i); // EMMA trigger (sent to TIGRESS DAQ)
            emTrigTime.push_back(trigger_hit->GetTime()/pow(10,9));
            emTrigEnergy.push_back(trigger_hit->GetEnergy());
            hasData = true; // We'll store branch info to the Data_#####.root file for this event
            if (tigress){ // start tigress - EMMA (inside Em Trigger loop)
              for (int tigIndex = 0; tigIndex < tigress->GetAddbackMultiplicity(); tigIndex++){
                add_hit = tigress->GetAddbackHit(tigIndex);
                suppAdd = add_hit->BGOFired();
                if (!suppAdd){
                  tigEmTrigTof.push_back(add_hit->GetTime() - trigger_hit->GetTime());
                }
              }
            } // end if tigress
            if (s3){ // start S3 - EMMA (inside Em Trigger loop)
              for (int s3index = 0; s3index < s3->GetPixelMultiplicity(); s3index++){ // start S3 Pixel multi 
                s3hit = s3->GetPixelHit(s3index);
                s3EmTrigTof.push_back(s3hit->GetTime() - trigger_hit->GetTime());
              }
            } // end if s3
          }
          //std::cout<<"Got EMMA timings"<<std::endl;
          icESum = 0; 
          for (int i = 0; i < emma->GetICMultiplicity(); i++){ // EMMA IC
            ic_hit = emma->GetICHit(i);
            icESum += ic_hit->GetEnergy();
            hasData = true;
			    	if(ic_hit->GetSegment() == 0){ // use timing of first segment
              icTime.push_back(ic_hit->GetTime());
            }
            if (tigress){ // start tigress - EMMA (inside Em IC loop)
              for (int tigIndex = 0; tigIndex < tigress->GetAddbackMultiplicity(); tigIndex++){
                add_hit = tigress->GetAddbackHit(tigIndex);
                suppAdd = add_hit->BGOFired();
                if (!suppAdd){
                  tigEmICTof.push_back(add_hit->GetTime() - ic_hit->GetTime());
                }
              }
            } // end if tigress
            if (s3){ // start S3 - EMMA (inside Em IC loop)
              for (int s3index = 0; s3index < s3->GetPixelMultiplicity(); s3index++){ // start S3 Pixel multi 
                s3hit = s3->GetPixelHit(s3index);
                s3EmICTof.push_back(s3hit->GetTime() - ic_hit->GetTime());
              }
            } // end if s3
          }
          //std::cout<<"Got EMMA IC Energy"<<std::endl;

          for (int emIndex = 0; emIndex < emma->GetMultiplicity(); emIndex++){ // emma multi loop 
	      	  em_hit = emma->GetEmmaHit(emIndex);
            emTime.push_back(em_hit->GetTime()/pow(10,9));
            if(trigger_hit != nullptr) tDE.push_back(em_hit->GetTime() - trigger_hit->GetTime());
            pgacXPos.push_back(em_hit->GetPosition().X());
            pgacYPos.push_back(em_hit->GetPosition().Y());
            hasData = true; // We'll store branch info to the Data_#####.root file for this event
            
            if (tigress){ // start tigress - EMMA
              for (int tigIndex = 0; tigIndex < tigress->GetMultiplicity(); tigIndex++){
                tig_hit = tigress->GetTigressHit(tigIndex);
                if(tig_hit != NULL){
                  suppTig = tig_hit->BGOFired();
                  if (!suppTig){
                    //hasData = true;
                    tigTheta.push_back(tig_hit->GetPosition().Theta() * r2d);
                  }
                }
              }
              for (int tigIndex = 0; tigIndex < tigress->GetAddbackMultiplicity(); tigIndex++){
                add_hit = tigress->GetAddbackHit(tigIndex);
                suppAdd = add_hit->BGOFired();

                if (!suppAdd){ // no BGO hit
                  addDoppRaw.push_back(add_hit->GetDoppler(Beta, & recoil_vec));
                  addANum.push_back(add_hit->GetArrayNumber());
                  addTime.push_back(add_hit->GetTime()/pow(10,9));
                  tigEmTof.push_back(add_hit->GetTime() - em_hit->GetTime());
                }
              }
            } // end tigress - EMMA

            if (s3){ // start S3 - EMMA 
              for (int s3index = 0; s3index < s3->GetPixelMultiplicity(); s3index++){ // start S3 Pixel multi 
                s3hit = s3->GetPixelHit(s3index);
                s3EmTof.push_back(s3hit->GetTime() - em_hit->GetTime());
              }
            } // end S3 - EMMA

            // Loop through EMMA Silicon hits
            for (int k = 0; k < emma->GetSiMultiplicity(); k++){ // EMMA Si multiplicity seems to just be 1
              si_hit = emma->GetSiHit(k); // This is the FP silicon
              fpSiE.push_back(si_hit->GetEnergy());
              fpSiTime.push_back(si_hit->GetTime()/pow(10,9));
              if(Neon_Gate->IsInside(si_hit->GetEnergy(), icESum)) NeGate = true;
              else NeGate = false;
              if(Fluorine_Gate->IsInside(si_hit->GetEnergy(), icESum)) FGate = true;
              else FGate = false;
              hasData = true; // We'll store branch info to the Data_#####.root file for this event
            
              //std::cout<< "Start TIGRESS" << std::endl;

              if (tigress){ // start tigress - EMMA (inside Em Si loop)
                for (int tigIndex = 0; tigIndex < tigress->GetAddbackMultiplicity(); tigIndex++){
                  add_hit = tigress->GetAddbackHit(tigIndex);
                  suppAdd = add_hit->BGOFired();
                  if (!suppAdd){
                    tigEmSiTof.push_back(add_hit->GetTime() - si_hit->GetTime());
                  }
                }
              } // end if tigress
              if (s3){ // start S3 - EMMA (inside Em Si loop)
                for (int s3index = 0; s3index < s3->GetPixelMultiplicity(); s3index++){ // start S3 Pixel multi 
                  s3hit = s3->GetPixelHit(s3index);
                  s3EmSiTof.push_back(s3hit->GetTime() - si_hit->GetTime());
                }
              } // end if s3
            
              //std::cout << "\nMade it to start of S3 chunk!";fflush(stdout);
              if (s3){ // start S3 - EMMA (inside Em Si loop)

                //if(s3->GetPixelMultiplicity() < 1) continue; // Require pixel hit to fill anything for S3 (rings, sectors, energies, angles, etc)

                hasData = true;
                double ringEnergy = 0., sectEnergy = 0.;
                double ringT = 0., sectT = 0.;
              
                for (int i = 0; i < s3->GetRingMultiplicity(); i++){
                  ring_hit = s3->GetRingHit(i);
                  ringNum.push_back(ring_hit->GetRing());
                  ringE.push_back(ring_hit->GetEnergy());
                  ringTime.push_back(ring_hit->GetTime()/pow(10,9));
                  if(i==0){ 
                    ringEnergy = ring_hit->GetEnergy();
                    ringT = ring_hit->GetTime();
                  }
                }
              
                //std::cout << "\nMade it to start of S3 sector!";fflush(stdout);
                for (int j = 0; j < s3->GetSectorMultiplicity(); j++){
                  sector_hit = s3->GetSectorHit(j);
                  sectorNum.push_back(sector_hit->GetSector());
                  sectorE.push_back(sector_hit->GetEnergy());
                  sectorTime.push_back(sector_hit->GetTime()/pow(10,9));
                  if(j==0){ 
                    sectEnergy = sector_hit->GetEnergy();
                    sectT = sector_hit->GetTime();
                  }
                }
              
                if (s3->GetRingMultiplicity() != 1 || s3->GetSectorMultiplicity() != 1 || 
                   (s3->GetRingMultiplicity() != 1 && s3->GetSectorMultiplicity() != 1)){ 
                  ringSecSingle = 0;
                }
                else ringSecSingle = 1;

                if(0 < s3->GetRingMultiplicity() && 0 < s3->GetSectorMultiplicity()){
                  ringSectEDiff.push_back(ringEnergy - sectEnergy);
                  ringSectTDiff.push_back(ringT - sectT);      
                }
                
                //std::cout << "\nMade it to start of S3 pixel!";fflush(stdout);
                for (int s3index = 0; s3index < s3->GetPixelMultiplicity(); s3index++){ // start S3 Pixel multi 
                  s3hit = s3->GetPixelHit(s3index);

                  s3EDiff.push_back(s3hit->GetEDiff());

                  s3Time.push_back(s3hit->GetTime()/pow(10,9));
                  s3TDiff.push_back(s3hit->GetTDiff());
                
                  s3posSmear = s3hit->GetPosition(s3_phi_offset,true); // 2nd argument = true is to smear uniformly (prettier plots).
                  s3XSmear.push_back(s3posSmear.X() + s3_x_offset);
                  s3YSmear.push_back(s3posSmear.Y() + s3_y_offset);

                  s3pos = s3hit->GetPosition(s3_phi_offset,false); // 2nd argument = true is to smear uniformly (prettier plots). When false the ring and sector widths are an error bar in the final analysis
                  s3pos.SetX(s3pos.X() + s3_x_offset);
                  s3pos.SetY(s3pos.Y() + s3_y_offset);
                  s3pos.SetZ(s3pos.Z() + s3_z_offset);
                  s3X.push_back(s3pos.X());
                  s3Y.push_back(s3pos.Y());
                  s3Z.push_back(s3pos.Z());

                  s3PixRing.push_back(s3hit->GetRing()); // The ring # associated to this pixel
                  s3PixSect.push_back(s3hit->GetSector()); // The sector # associated to this pixel
                
                  // ============ S3 triton lab angles ============ //
                  thetalab = s3pos.Theta(); // radians
                  s3Theta.push_back(thetalab * r2d); // S3 lab angle
                  double theta_s3_ring = TMath::Pi() - thetalab; // Angle of S3 ring to beam axis -> for effective thicknesses (energy loss)
                  // ============================================= //
                  // ========== S3 triton lab energies =========== //
                  ekin = s3hit->GetEnergy(); // Uncorrected lab energy
                  ekinDLCor = ekin + srim_3H_in_Si->GetEnergyLost(ekin, s3DL/TMath::Cos(theta_s3_ring), 0.001); // Elab corrected for S3 dead layer
                  ekinDLTarCor = ekinDLCor + srim_3H_in_LiF->GetEnergyLost(ekinDLCor, (targetThicknessum/2)/TMath::Cos(theta_s3_ring), 0.001); // Elab corrected for S3 dead layer and the front half of target 
                  s3E.push_back(ekin);
                  s3EDLCor.push_back(ekinDLCor); // Corrected for dead layer
                  s3EDLTarCor.push_back(ekinDLTarCor); // Corrected for S3 dead layer and the front half of target
                  // ============================================= //
                
                  // =============== Recoil Ex =============== //
                  exc = reac->GetExcEnergy(ekin * 1e-3, thetalab, 2); // Uncorrected Ex
                  excE.push_back(exc);
                  excDLCor = reac->GetExcEnergy(ekinDLCor * 1e-3, thetalab, 2); // DL corrected Ex
                  excEDLCor.push_back(excDLCor);
                  excDLTarCor = reac->GetExcEnergy(ekinDLTarCor * 1e-3, thetalab, 2); // DL and 1/2 LiF thickness corrected Ex
                  excEDLTarCor.push_back(excDLTarCor);
                  reac->SetExcEnergy(excDLTarCor);
                  // ========================================= //

                  thetacm = reac->ConvertThetaLabToCm(thetalab,2); // 2 specifies we want angle of the ejectile (light particles)
                  s3ThetaCm.push_back(thetacm * r2d);

                  // =============== Recoil properties =============== //
                  rekin = reac->GetTLabFromThetaCm(TMath::Pi() - thetacm, 3) * 1e3; // Get lab energy of heavy recoil (3)
                  beta_vel = reac->AnalysisBeta(rekin * 1e-3, 3); // Get beta (velocity) of heavy recoil
                  recoiltheta = reac->ConvertThetaCmToLab(thetacm, 3); // Get lab angle of heavy recoil
                  s3RecPhi.push_back( (s3pos.Phi() - TMath::Pi())*r2d );
						      s3RecKin.push_back(rekin);
						      s3RecVang.push_back( (recoiltheta*TMath::Cos((s3pos.Phi() - TMath::Pi())))*r2d );
						      s3RecHang.push_back( (recoiltheta*TMath::Sin((s3pos.Phi() - TMath::Pi())))*r2d );
                  s3RecTheta.push_back(recoiltheta * r2d);
                  recoil_vec.SetMagThetaPhi(1., recoiltheta, s3pos.Phi() - TMath::Pi()); // recoil_vec set here, this gives the angle between heavy recoil (calculated recoil theta) and light particle (measured s3 phi)
                  // ================================================= //

                  //std::cout<<"TIGRESS - S3"<<std::endl;
                  // TIGRESS - S3 - EMMA 
                  if(tigress){
                    for (int tigIndex = 0; tigIndex < tigress->GetMultiplicity(); tigIndex++){
                      tig_hit = tigress->GetTigressHit(tigIndex);
                      suppAdd = tig_hit->BGOFired();
                      if(!suppAdd){  // BGO suppressor condition
                        tigDopp.push_back(tig_hit->GetDoppler(beta_vel, &recoil_vec)); // using recoil_vec
                      }
                    }
                    for (int tigIndex = 0; tigIndex < tigress->GetAddbackMultiplicity(); tigIndex++){
                      add_hit = tigress->GetAddbackHit(tigIndex);
                      suppAdd = add_hit->BGOFired();
                      if(!suppAdd){ // BGO suppressor condition
                        addDopp.push_back(add_hit->GetDoppler(beta_vel, &recoil_vec)); // using recoil_vec
                        addDoppSum += add_hit->GetDoppler(beta_vel, &recoil_vec);
                        tigS3Tof.push_back(add_hit->GetTime() - s3hit->GetTime());
                      }
                      
                      // BGO suppressor condition and addback energy threshold and TIGRESS - EMMA timing gate
                      if(!suppAdd && add_hit->GetEnergy() > addE_thresh && gate1D((add_hit->GetTime() - em_hit->GetTime()), tig_emma_T[0], tig_emma_T[1])){
                      
                        addDopp_S3.push_back(add_hit->GetDoppler(beta_vel, &recoil_vec)); // using recoil_vec
                        addDoppSum_S3 += add_hit->GetDoppler(beta_vel, &recoil_vec);
                    
                        // S3 - EMMA time gate 
                        if(gate1D(s3hit->GetTime() - em_hit->GetTime(), s3_emma_T[0], s3_emma_T[1])){
                          s3E_TigS3Emma.push_back(s3hit->GetEnergy());
                          thetaCm_TigS3Emma.push_back(thetacm * r2d);
                          addDopp_TigS3Emma.push_back(add_hit->GetDoppler(beta_vel, &recoil_vec)); // using recoil_vec
                          addDoppSum_TigS3Emma += add_hit->GetDoppler(beta_vel, &recoil_vec);
                          //std::cout<<"Got EMMA-TIGRESS-S3 Doppler E"<<std::endl;
                        } // end S3 - EMMA time gate
                      }

                    }
                  } // end tigress

                } // end S3 Pixel multi 
              } // end S3 
              //std::cout<<"End of S3"<<std::endl;
          
            } // end loop through EMMA silicon hits (important to check this event is inside EMMA PID gate)
          } // end emma multi loop

        } // end if EMMA
        //std::cout<<"End EMMA Loop"<<std::endl;
        
        // Fill the thread-local tree
        if(hasData) tout->Fill();

      } // end entry loop
      
      { // Fill the local counters
      std::lock_guard<std::mutex> lock(counterMutex);
      tig_counter += local_tig_counter;
      s3_counter += local_s3_counter;
      emma_counter += local_emma_counter;
      tig_emma_counter += local_tig_emma_counter;
      ssb_counter += local_ssb_counter;
      }

      infile.Close();
      fout->Write();
      fout->Close();
    });
  } // end thread loop

  // Join all threads
  for (auto& thread : threads) {
      thread.join();
  }
  
  // filling analysis tree
  std::cout << "Entry " << analentries << " of " << analentries << ", 100% complete" << std::endl; std::fflush(stdout); 
  std::cout << "Event sorting complete" << std::endl;

	std::cout	<< analentries << " events, " << tig_emma_counter << " containing TIGRESS + EMMA, " 
            << tig_counter << " containing TIGRESS, " << s3_counter << " containing S3 pixel, " 
            << emma_counter << " containing EMMA" << std::endl;

  // Merge the thread-local root trees into one
  std::cout << "Writing data  to " << outfile << std::endl; std::fflush(stdout);

  TFileMerger merger;
  merger.OutputFile(outfile);
  for (int t = 0; t < nThreads; ++t){
    std::string threadFileName = Form("%s_thread_%d.root", baseOutFile.c_str(), t);
    merger.AddFile(threadFileName.c_str());
  }
  merger.Merge();

  TFile *f = new TFile(outfile, "UPDATE");  
  //TObjString infoString = new TObjString("Gates applied: ");
  f->WriteTObject(new TObjString("Gates applied: 21Ne EMMA PID, *_S3 (tig add time - EMMA time) = 450 - 700, *_TigS3EMMA (s3 time - emma time) = 450 - 750"), "info", "overwrite");
  //infoString.Write("Info");
  f->Close();

  // Delete sub files
  std::cout << "Deleting sub files generated from single threads " << std::endl; std::fflush(stdout);
  for (int t = 0; t < nThreads; ++t){
    std::string threadFileName = Form("%s_thread_%d.root", baseOutFile.c_str(), t);
    std::remove(threadFileName.c_str());
  }

  std::cout<<"Done ^_^"<<std::endl;
}

int main(int argc, char **argv){
  TStopwatch twatch;
  twatch.Start(); 

  SortCode *mysort = new SortCode();

  char const * afile;
  char const * outfile;
  char const * calfile;
  char const * s3dl;
  char const * cutfile;
  int nthreads;
  std::cout << "Starting sortcode" << std::endl;

  std::string grsi_path = getenv("GRSISYS"); // Finds the GRSISYS path to be used by other parts of the grsisort code
  if (grsi_path.length() > 0){
    grsi_path += "/";
  }
  // Read in grsirc in the GRSISYS directory to set user defined options on grsisort startup
  grsi_path += ".grsirc";
  gEnv->ReadFile(grsi_path.c_str(), kEnvChange);
  TParserLibrary::Get()->Load();

  // Input-chain-file, output-histogram-file
  if (argc == 1){
    std::cout << "Insufficient arguments, provide analysis tree" << std::endl;
    twatch.Stop();
    twatch.Print();
    return 0;
  } else if (argc == 2) {
    afile = argv[1];
    //calfile = "CalibrationFile.cal";
    //calfile = "CalibrationFile2020Nov20.cal";
    calfile = "CalibrationFile_Dec19.cal";
    outfile = "Histograms.root";
    printf("Analysis file: %s\nCalibration file: %s\nOutput file: %s\n", afile, calfile, outfile);
    mysort->SortData(afile, calfile, outfile);
  } else if (argc == 3) {
    afile = argv[1];
    calfile = argv[2];
    outfile = "Histograms.root";
    printf("Analysis file: %s\nCalibration file: %s\nOutput file: %s\n", afile, calfile, outfile);
    mysort->SortData(afile, calfile, outfile);
  } else if (argc == 4) {
    afile = argv[1];
    calfile = argv[2];
    outfile = argv[3];
    printf("Analysis file: %s#define Sortcode_cxx\nCalibration file: %s\nOutput file: %s\n", afile, calfile, outfile);
    mysort->SortData(afile, calfile, outfile);
  } else if (argc == 5) {
    afile = argv[1];
    calfile = argv[2];
    outfile = argv[3];
    s3dl = argv[4];
    printf("Analysis file: %s\nCalibration file: %s\nOutput file: %s\nS3 dead layer: %s\n", afile, calfile, outfile, s3dl);
    mysort->SortData(afile, calfile, outfile, s3dl);
  } else if (argc == 6) {
    afile = argv[1];
    calfile = argv[2];
    outfile = argv[3];
    s3dl = argv[4];
    cutfile = argv[5];
    printf("Analysis file: %s\nCalibration file: %s\nOutput file: %s\nS3 dead layer: %s\nCuts File: %s\n", afile, calfile, outfile, s3dl, cutfile);
    mysort->SortData(afile, calfile, outfile, s3dl, cutfile);
  } else if (argc == 7){
    afile = argv[1];
    calfile = argv[2];
    outfile = argv[3];
    s3dl = argv[4];
    cutfile = argv[5];
    nthreads = atoi(argv[6]);
    printf("Analysis file: %s\nCalibration file: %s\nOutput file: %s\nS3 dead layer: %s\nCuts File: %s\nNumber of threads: %d\n", afile, calfile, outfile, s3dl, cutfile, nthreads);
    mysort->SortData(afile, calfile, outfile, s3dl, cutfile, nthreads);
  } else{
    std::cout << "Incorrect arguments" << std::endl;
    std::cout << "SortData analysis_tree cal_file(optional) out_file(optional) S3_DL(optional) cut_file(optional) num_threads(optional)" << std::endl;
    twatch.Stop();
    twatch.Print();
    return 0;
  }

  twatch.Stop();
  twatch.Print();
  return 0;
}