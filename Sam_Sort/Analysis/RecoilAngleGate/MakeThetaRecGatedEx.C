void MakeThetaRecGatedEx() {
    // Read in input file and histograms
    TFile* inFile = TFile::Open("RecoilPlotsMT.root");
    TH1F *h_Ex          = (TH1F*)inFile->Get("hEx");
    TH1F *h_Ex_RecThetaInEMMAaccep    = (TH1F*)inFile->Get("hEx_RecThetaInEMMAaccep");
    TH1F *h_Ex_RecThetaAboveEMMAaccep = (TH1F*)inFile->Get("hEx_RecThetaAboveEMMAaccep");
    TH1F *h_Ex_RecThetaAbove5_2deg    = (TH1F*)inFile->Get("hEx_RecThetaAbove5_2deg");

    // Plot style
    gStyle->SetOptStat(0);
    h_Ex_RecThetaInEMMAaccep->SetLineColor(kGreen);
    h_Ex_RecThetaAboveEMMAaccep->SetLineColor(kRed);
    h_Ex_RecThetaAbove5_2deg->SetLineColor(kYellow-3);

    // Create Legend
    TLegend* leg = new TLegend(0.7, 0.75, 0.88, 0.88);
    leg->AddEntry(h_Ex, "No recoil angle gate", "l");
    leg->AddEntry(h_Ex_RecThetaInEMMAaccep, "Recoil theta < 4.2 deg", "l");
    leg->AddEntry(h_Ex_RecThetaAboveEMMAaccep, "Recoil theta > 4.2 deg", "l");
    leg->AddEntry(h_Ex_RecThetaAbove5_2deg, "Recoil theta > 5.2 deg", "l");

    // Draw histograms
    TCanvas* c1 = new TCanvas("c1", "S3 excitation energy gated on recoil theta", 800, 600);
    h_Ex->Draw();
    h_Ex_RecThetaInEMMAaccep->Draw("SAME");
    h_Ex_RecThetaAboveEMMAaccep->Draw("SAME");
    h_Ex_RecThetaAbove5_2deg->Draw("SAME");
    leg->Draw();

    c1->SaveAs("Ex_RecoilThetaGated.root");
}