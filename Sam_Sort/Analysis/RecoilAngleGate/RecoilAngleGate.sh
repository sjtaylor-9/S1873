#!/bin/bash

g++ RecoilAngles.cxx -O2 -std=c++17 \
    `root-config --cflags --libs` \
    -pthread \
    -I$GRSISYS/include -L$GRSISYS/lib `grsi-config --cflags --all-libs --GRSIData-libs` -I$GRSISYS/GRSIData/include -L$GRSISYS/GRSIData/lib \
    -o RecoilAngles

# Usage: <executable> <path/to/BranchFiles/AllRuns.root> <output file directory> <no. of threads>
./RecoilAngles ../../../BranchFiles/Runs_52829-52928.root RecoilPlotsMT.root 4

# -l = starts ROOT in batch mode (no graphics)
# -q = exits ROOT after macro finishes
# -b = runs macro in batch mode (no interactive prompt)
root -l -q -b MakeThetaRecGatedGammaSpec.C
root -l -q -b MakeThetaRecGatedEx.C

g++ CompareGammaCounts.cxx -O2 -std=c++17 `root-config --cflags --libs` -o CompareGammaCounts
# Usage: <executable> <input file> <output file>
./CompareGammaCounts "GammaSpec_RecoilGates.root" "GammaCounts.dat"