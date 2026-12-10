void MakeThetaRecGatedGammaSpec() {
    // Read in input file and histograms
    TFile* inFile = TFile::Open("RecoilPlotsMT.root");
    TH1F *h_dopE_addback_gated          = (TH1F*)inFile->Get("hdopE_addback_gated");
    TH1F *h_dopE_RecThetaInEMMAaccep    = (TH1F*)inFile->Get("hdopE_RecThetaInEMMAaccep");
    TH1F *h_dopE_RecThetaAboveEMMAaccep = (TH1F*)inFile->Get("hdopE_RecThetaAboveEMMAaccep");
    TH1F *h_dopE_RecThetaAbove5_2deg    = (TH1F*)inFile->Get("hdopE_RecThetaAbove5_2deg");

    // Plot style
    gStyle->SetOptStat(0);
    h_dopE_RecThetaInEMMAaccep->SetLineColor(kGreen);
    h_dopE_RecThetaAboveEMMAaccep->SetLineColor(kRed);
    h_dopE_RecThetaAbove5_2deg->SetLineColor(kYellow-3);

    // Create Legend
    TLegend* leg = new TLegend(0.7, 0.75, 0.88, 0.88);
    leg->AddEntry(h_dopE_addback_gated, "No recoil angle gate", "l");
    leg->AddEntry(h_dopE_RecThetaInEMMAaccep, "Recoil theta < 4.2 deg", "l");
    leg->AddEntry(h_dopE_RecThetaAboveEMMAaccep, "Recoil theta > 4.2 deg", "l");
    leg->AddEntry(h_dopE_RecThetaAbove5_2deg, "Recoil theta > 5.2 deg", "l");

    // Draw histograms
    TCanvas* c1 = new TCanvas("c1", "Gamma spec gated on recoil theta", 800, 600);
    h_dopE_addback_gated->Draw();
    h_dopE_RecThetaInEMMAaccep->Draw("SAME");
    h_dopE_RecThetaAboveEMMAaccep->Draw("SAME");
    h_dopE_RecThetaAbove5_2deg->Draw("SAME");
    leg->Draw();

    c1->SaveAs("GammaSpec_RecoilGates.root");
}