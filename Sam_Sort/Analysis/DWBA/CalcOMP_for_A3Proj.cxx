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

double ReducedRadius(double nucleon_radius, double offset_radius, int A) {
    // In the liquid drop model the radius of the nucleus is R = r*A^1/3, where r is the approximate radius of a nucleon
    // In the CH89 and GDP08 global OMP parameterisations the radius of the target nucleus' central potentials is defined as R = r*A^1/3 + r0, where r0 [fm] is an offset term
    // Fresco uses the reduced radii as inputs. Reduced radius is defined as R/A^1/3
    return (nucleon_radius * pow(static_cast<double>(A), 1.0/3.0) + offset_radius) / (pow(static_cast<double>(A), 1.0/3.0));
}

double CoulombE(int ZP, int ZT, double RC) {
    // e^2 = hbar * c [MeV fm] * fine structure constant = 1.44 MeVfm
    double e2 = 197.32698 * (1/137.036);  
    return 6 * ZP * ZT / (5 * RC) * e2; // Coulomb energy in MeV
}

double calc_Vr(double V0, double Ve, double EA3, double EC) {    
    // This is the equation for the depth of the real volume term in the GDP08 global OMP parameterisation
    // Vr = V0 + Ve(E(A=3) - ECoulomb)
    return V0 + Ve * (EA3 - EC);
}

double calc_Wv(double Wv0, double Wve0, double Wvew, double EA3, double EC) {
    // This is the equation for the depth of the imaginary volume term in the GDP08 global OMP parameterisation
    // Wv = Wv0(1 + exp((Wve0 - (E(A=3) - EC)) / Wvew)))^-1
    return Wv0 * pow((1 + exp((Wve0 - (EA3 - EC)) / Wvew)), -1.0);
}

double calc_Ws(double Ws0, double Wst, double Wse0, double Wsew, double EA3, double EC, int AT, int ZT, int ZP) {
    // This is the equation for the depth of the imaginary surface term in the GDP08 global OMP parameterisation
    // Ws = (Ws0 +- Wst * isospin_asym_target) * (1 + exp((Wse0 - (E(A=3) - EC)) / Wsew))^-1

    double isospin_asym_target = (double)(AT - 2 * ZT) / AT; // Isospin asymmetry parameter of the target nucleus
    // The sign of the isospin asymmetry term depends on the projectile type (+ for 3He or - for 3H)
    if (ZP == 1) {
        return (Ws0 - 34.2 * isospin_asym_target) * pow((1 + exp((Wse0 - (EA3 - EC)) / Wsew)), -1.0);
    } else if (ZP == 2) {
        return (Ws0 + 34.2 * isospin_asym_target) * pow((1 + exp((Wse0 - (EA3 - EC)) / Wsew)), -1.0);
    }

    throw std::invalid_argument("Projectile Z must be 1 (triton) or 2 (3He)");
}

int main(int argc, char* argv[]) {

    // ===================== GDP08 global OMP parameters for A=3 (3He and 3H) projectiles ===================== //
    
    double V0 = 118.3; // MeV --> depth of real central potential
    double Ve = -0.13; // MeV --> coefficient of the energy-dependent term of the real central potential
    double aV = 0.82; // fm --> real diffuseness
    double rV = 1.30; // fm --> constant representing average radius of nucleon in liquid drop model calculation of real radius of central potential
    double rV0 = -0.48; // fm --> offset term for radius of real central potential

    double Wv0 = 38.5; // MeV --> depth of absorptive central potential
    double Wve0 = 156.1; // MeV --> coefficient of the energy-dependent term of the absorptive central potential
    double Wvew = 52.4; // MeV --> width of the energy-dependent term of the absorptive central potential
    double aw = 0.84; // fm --> imaginary diffuseness (volume and surface diffuseness parameters are the same)
    double rw = 1.31; // fm --> constant representing average radius of nucleon in liquid drop model calculation of imaginary radii (imaginary volume and surface radii are the same)
    double rw0 = -0.13; // fm --> offset term for radius of imaginary potentials (volume and surface radii are the same)
    double Ws0 = 35.0; // MeV --> depth of absorptive surface potential
    double Wst = 34.2; // MeV --> coefficient of the isospin asymmetry term of the absorptive surface potential
    double Wse0 = 30.8; // MeV --> coefficient of the energy-dependent term of the absorptive surface potential
    double Wsew = 106.4; // MeV --> width of the energy-dependent term of the absorptive surface potential
    
    double rC = 1.24; // fm --> reduced Coulomb radius of target nuclei
    double rC0 = 0.12; // fm --> Coulomb radius offset term

    // ======================================================================================================== //

    int Zproj = std::stoi(argv[1]); // Aproj = 3
    int Ztarget = std::stoi(argv[2]);
    int Atarget = std::stoi(argv[3]);
    double EA3 = std::stod(argv[4]); // MeV --> energy of the A=3 projectile in the laboratory frame
    std::string isotope = getNuclideSymbol(Ztarget, Atarget);
    if (Zproj == 1) {
        printf("Calculating the GDP08 global OMP parameters for a triton projectile incident on %s target at %f MeV in the lab frame\n", isotope.c_str(), EA3);
    } else if (Zproj == 2) {
        printf("Calculating the GDP08 global OMP parameters for a 3He projectile incident on %s target at %f MeV in the lab frame\n", isotope.c_str(), EA3);
    } else {
        printf("The GDP08 global OMP is only valid for 3He or 3H projectiles\n");
        return 1;
    }

    double ReducedCoulombRadius = ReducedRadius(rC, rC0, Atarget);
    double CoulombRadius = ReducedCoulombRadius * pow(static_cast<double>(Atarget), 1.0/3.0);
    double CoulombEnergy = CoulombE(Zproj, Ztarget, CoulombRadius);

    double ReducedRealVolumeRadius = ReducedRadius(rV, rV0, Atarget);
    double ReducedImaginaryRadius = ReducedRadius(rw, rw0, Atarget);

    double volumeReal = calc_Vr(V0, Ve, EA3, CoulombEnergy);
    double volumeAbsorptive = calc_Wv(Wv0, Wve0, Wvew, EA3, CoulombEnergy);
    double surfaceAbsorptive = calc_Ws(Ws0, Wst, Wse0, Wsew, EA3, CoulombEnergy, Atarget, Ztarget, Zproj);

    std::cout << "Depth of the real central potential (volume term): " << volumeReal << " MeV" << std::endl;
    std::cout << "Reduced radius of the real central potential: " << ReducedRealVolumeRadius << " fm" << std::endl;
    std::cout << "Real diffuseness of the target nucleus: " << aV << " fm" << std::endl;
    std::cout << "Depth of the absorptive central potential (volume term): " << volumeAbsorptive << " MeV" << std::endl;
    std::cout << "Depth of the absorptive surface potential: " << surfaceAbsorptive << " MeV" << std::endl;
    std::cout << "Reduced radius of the imaginary central and surface potentials: " << ReducedImaginaryRadius << " fm" << std::endl;
    std::cout << "Imaginary (volume and surface) difffuseness of the target nucleus: " << aw << " fm" << std::endl;
    std::cout << "Reduced Coulomb radius of the target nucleus: " << ReducedCoulombRadius << " fm" << std::endl;
    std::cout << "Coulomb energy of interaction: " << CoulombEnergy << " MeV" << std::endl;

    return 0;
}