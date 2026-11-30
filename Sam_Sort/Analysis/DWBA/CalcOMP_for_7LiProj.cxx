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

double PotentialRadius(double nucleon_radius, int A) {
    // In the liquid drop model the radius of the nucleus is R = r*A^1/3, where r is the approximate radius of a nucleon
    // In the CH89 and GDP08 global OMP parameterisations the radius of the target nucleus' central potentials is defined as R = r*A^1/3
    // Fresco uses the reduced radii as inputs. Reduced radius is defined as R/A^1/3
    return nucleon_radius * pow(static_cast<double>(A), 1.0/3.0);
}

double calc_Vr(double V0, double V1, double V2, double E7Li) {    
    // This is the equation for the depth of the real volume term in the GDP08 global OMP parameterisation
    // Vr = V0 + V1*E(7Li) + V2*E^2(7Li)
    return V0 + V1 * E7Li + V2 * pow(E7Li, 2);
}

double calc_Ws(double W0, double W1, double E7Li) {
    // This is the equation for the depth of the imaginary volume term in the GDP08 global OMP parameterisation
    // Ws = max{0,W0 + W1 * E(7Li)}
    return std::max(0.0, W0 + W1 * E7Li);
}

double calc_Wv(double U0, double U1, double U2, double E7Li) {
    // This is the equation for the depth of the imaginary surface term in the GDP08 global OMP parameterisation
    // Ws = (Ws0 +- Wst * isospin_asym_target) * (1 + exp((Wse0 - (E(A=3) - EC)) / Wsew))^-1

    return std::max(0.0, U0 + U1 * E7Li + U2 * pow(E7Li, 2));
}

int main(int argc, char* argv[]) {

    int Ztarget = std::stoi(argv[1]);
    int Atarget = std::stoi(argv[2]);
    double E7Li = std::stod(argv[3]); // MeV --> energy of the A=3 projectile in the laboratory frame
    std::string isotope = getNuclideSymbol(Ztarget, Atarget);
    printf("Calculating the global OMP parameters for a 7Li projectile incident on %s target at %f MeV in the lab frame\n", isotope.c_str(), E7Li);

    // ===================== GDP08 global OMP parameters for A=3 (3He and 3H) projectiles ===================== //
    
    double V0 = 181.658; // MeV
    double V1 = -0.0255;
    double V2 = -0.000627;
    
    double W0 = 40.506; // MeV
    double W1 = -0.125;
    double U0 = 11.092; // MeV
    double U1 = 0.317;
    double U2 = -0.000223;

    double rV; // fm --> reduced radius of the real volume potential
    if (Atarget > 100){rV = 1.238;}
    else {rV = 1.188;}
    double rW = 1.593; // fm --> reduced radius of the imaginary volume potential
    double rS = 1.182; // fm --> reduced radius of the imaginaty surface potential

    double aV = 0.852; // fm --> real diffuseness
    double aW = 0.598; // fm --> imaginary volume diffuseness
    double aS = 0.869; // fm --> imaginary surface diffuseness

    double rC = 1.802; // fm --> reduced Coulomb radius of target nuclei

    // ======================================================================================================== //

    double volumeReal = calc_Vr(V0, V1, V2, E7Li);
    double volumeAbsorptive = calc_Wv(U0, U1, U2, E7Li);
    double surfaceAbsorptive = calc_Ws(W0, W1, E7Li);

    std::cout << "Depth of the real central potential (volume term): " << volumeReal << " MeV" << std::endl;
    std::cout << "Reduced radius of the real central potential: " << rV << " fm" << std::endl;
    std::cout << "Real diffuseness of the target nucleus: " << aV << " fm" << std::endl;
    std::cout << "Depth of the absorptive central potential (volume term): " << volumeAbsorptive << " MeV" << std::endl;
    std::cout << "Reduced radius of the imaginary central potential: " << rW << " fm" << std::endl;
    std::cout << "Imaginary volume difffuseness of the target nucleus: " << aW << " fm" << std::endl;
    std::cout << "Depth of the absorptive surface potential: " << surfaceAbsorptive << " MeV" << std::endl;
    std::cout << "Reduced radius of the imaginary surface potential: " << rS << " fm" << std::endl;
    std::cout << "Imaginary volume difffuseness of the target nucleus: " << aS << " fm" << std::endl;
    std::cout << "Reduced Coulomb radius of the target nucleus: " << rC << " fm" << std::endl;

    return 0;
}