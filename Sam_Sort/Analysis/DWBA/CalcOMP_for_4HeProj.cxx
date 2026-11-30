#include <iostream>
#include <cmath>
#include <array>
#include <stdexcept>

// Returns element symbol formatted as AElementSymbol
std::string getNuclideSymbol(int Ztarget, int Atarget) {
    static constexpr std::array<const char*, 119> kElements = {
        "n",  // Z = 0 (neutron)
        "H",  "He", "Li", "Be", "B",  "C",  "N",  "O",  "F",  "Ne",
        "Na", "Mg", "Al", "Si", "P",  "S",  "Cl", "Ar", "K",  "Ca",
        "Sc", "Ti", "V",  "Cr", "Mn", "Fe", "Co", "Ni", "Cu", "Zn",
        "Ga", "Ge", "As", "Se", "Br", "Kr", "Rb", "Sr", "Y",  "Zr",
        "Nb", "Mo", "Tc", "Ru", "Rh", "Pd", "Ag", "Cd", "In", "Sn",
        "Sb", "Te", "I",  "Xe", "Cs", "Ba", "La", "Ce", "Pr", "Nd",
        "Pm", "Sm", "Eu", "Gd", "Tb", "Dy", "Ho", "Er", "Tm", "Yb",
        "Lu", "Hf", "Ta", "W",  "Re", "Os", "Ir", "Pt", "Au", "Hg",
        "Tl", "Pb", "Bi", "Po", "At", "Rn", "Fr", "Ra", "Ac", "Th",
        "Pa", "U",  "Np", "Pu", "Am", "Cm", "Bk", "Cf", "Es", "Fm",
        "Md", "No", "Lr", "Rf", "Db", "Sg", "Bh", "Hs", "Mt", "Ds",
        "Rg", "Cn", "Nh", "Fl", "Mc", "Lv", "Ts", "Og"
    };

    if (Ztarget < 0 || static_cast<size_t>(Ztarget) >= kElements.size()) {
        throw std::out_of_range("Invalid atomic number Z: " + std::to_string(Ztarget));
    }

    return std::to_string(Atarget) + kElements[Ztarget];
}

double calc_Vr(double E4He, int Z, int A, double E3) {    
    // This is the equation for the depth of the real volume term in the 4He Avrigeanu global OMP parameterisation
    // VR = V0 + V1 * Z/A^1/3 + V2 * E
     
    if (E4He > E3) {
        double V0 = 116.5; // MeV
        double V1 = 0.337; // MeV
        double V2 = -0.453; // MeV
        return V0 + V1 * Z * pow(static_cast<double>(A), 1.0/3.0) + V2 * E4He;

    } else {
        double V0 = 165.0; // MeV
        double V1 = 0.733; // MeV
        double V2 = -2.64; // MeV
        return V0 + V1 * Z * pow(static_cast<double>(A), 1.0/3.0) + V2 * E4He;
    }

}

double calc_Wv(int A, double E4He) {
    // This is the equation for the depth of the imaginary volume term in the 4He Avrigeanu global OMP parameterisation
    // WV = WV0 + WV1 * A^1/3 + WV2 * E

    double WV0 = 2.73; // MeV
    double WV1 = 2.88; // MeV
    double WV2 = 1.11; // MeV

    return WV0 - WV1 * pow(static_cast<double>(A), 1.0/3.0) + WV2 * E4He;
}

double calc_WD(int A, double E4He, double E1, double E2) {
    // This is the equation for the depth of the imaginary surface term in the 4He Avrigeanu global OMP parameterisation
    
    if (E4He <= E1) {
        return 4.0; // MeV
    } else if (E1 < E4He && E4He <= E2) {
        return 22.2 + 4.57 * pow(static_cast<double>(A), 1.0/3.0) - 7.446 * E2 + 6 * E4He; // MeV
    } else { // E4He > E2
        return 22.2 + 4.57 * pow(static_cast<double>(A), 1.0/3.0) - 1.446 * E4He; // MeV
    }
}

int main(int argc, char* argv[]) {

    int Ztarget = std::stoi(argv[1]);
    int Atarget = std::stoi(argv[2]);
    double Ealpha = std::stod(argv[3]); // MeV --> energy of the A=3 projectile in the laboratory frame
    std::string isotope = getNuclideSymbol(Ztarget, Atarget);
    printf("Calculating the global OMP parameters for a 4He projectile incident on %s target at %f MeV in the lab frame\n", isotope.c_str(), Ealpha);

    double Eparam2 = (2.59 + 10.4 / Atarget) * Ztarget / (2.66 + 1.36 * pow(static_cast<double>(Atarget), 1.0/3.0));
    double Eparam1 = -3.03 - 0.762 * pow(static_cast<double>(Atarget), 1.0/3.0) + 1.24 * Eparam2;
    double Eparam3 = 22.2 + 0.181 * Ztarget / pow(static_cast<double>(Atarget), 1.0/3.0);
    double Eparam4 = 291. - 0.22 * Ztarget / pow(static_cast<double>(Atarget), 1.0/3.0);

    std::cout << "The energy parameter E1 is: " << Eparam1 << " MeV" << std::endl;
    std::cout << "The energy parameter E2 is: " << Eparam2 << " MeV" << std::endl;
    std::cout << "The energy parameter E3 is: " << Eparam3 << " MeV" << std::endl;
    std::cout << "The energy parameter E4 is: " << Eparam4 << " MeV" << std::endl;

    // =========================== The global OMP parameters for alpha projectiles ============================ //
    double rR; // Reduced radius of the real volume potential
    if (Ealpha > 25) { // 25 MeV
        rR = 1.18 + 0.012 * Ealpha; // fm
    } else {
        rR = 1.48; // fm
    }
    double aR; // Real volume diffuseness
    if (Ealpha <= Eparam2) {
        aR = 0.631 + (0.016 - 0.001 * Eparam2) * Ztarget / pow(static_cast<double>(Atarget), 1.0/3.0); // fm
    } else if (Ealpha > Eparam2 && Ealpha <= Eparam4) {
        aR = 0.631 + 0.016 * Ztarget / pow(static_cast<double>(Atarget), 1.0/3.0) - (0.001 * Ztarget / pow(static_cast<double>(Atarget), 1.0/3.0)) * Ealpha; // fm
    } else if (Ealpha > Eparam4) {
        aR = 0.684 - 0.016 * Ztarget / pow(static_cast<double>(Atarget), 1.0/3.0) - (0.0026 - 0.00026 * Ztarget / pow(static_cast<double>(Atarget), 1.0/3.0)) * Ealpha; // fm
    }

    double rV = 1.34; // fm --> reduced radius of the imaginary volume potential
    double aV = 0.50; // fm --> imaginary volume diffuseness
    double rD; // Reduced radius of the imaginary surface potential
    if (Atarget > 152) {
        rD = std::max(1.74 - 0.01 * Ealpha, 1.52); // fm
    } else {
        rD = 1.52; // fm
    }
    double aD = 0.729 - 0.074 * pow(static_cast<double>(Atarget), 1.0/3.0); // fm --> imaginary surface diffuseness

    double rC = 1.3; // fm --> reduced Coulomb radius of target nuclei
    // ======================================================================================================== //

    double volumeReal = calc_Vr(Ealpha, Ztarget, Atarget, Eparam3);
    double volumeAbsorptive = calc_Wv(Atarget, Ealpha);
    double surfaceAbsorptive = calc_WD(Atarget, Ealpha, Eparam1, Eparam2);

    std::cout << "Depth of the real central potential (volume term): " << volumeReal << " MeV" << std::endl;
    std::cout << "Reduced radius of the real central potential: " << rR << " fm" << std::endl;
    std::cout << "Real diffuseness of the target nucleus: " << aR << " fm" << std::endl;
    std::cout << "Depth of the absorptive central potential (volume term): " << volumeAbsorptive << " MeV" << std::endl;
    std::cout << "Reduced radius of the imaginary central potential: " << rV << " fm" << std::endl;
    std::cout << "Imaginary volume difffuseness of the target nucleus: " << aV << " fm" << std::endl;
    std::cout << "Depth of the absorptive surface potential: " << surfaceAbsorptive << " MeV" << std::endl;
    std::cout << "Reduced radius of the imaginary surface potential: " << rD << " fm" << std::endl;
    std::cout << "Imaginary volume difffuseness of the target nucleus: " << aD << " fm" << std::endl;
    std::cout << "Reduced Coulomb radius of the target nucleus: " << rC << " fm" << std::endl;

    return 0;
}