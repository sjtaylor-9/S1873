#!/bin/bash

DATASET=$1
FIXMEAN=$2
FIXSIGMA=$3

# Uses input argument to determine whether 2019 or 2020 data should be fit
if [[ $DATASET == "2019" ]]; then
    INPUTDIR="/shared/physics/physdata/nuclear/Nuclear_Astro/EMMA/S1873/york/HistFiles/Runs_52040-52164.root"
elif [[ $DATASET == "2020" ]]; then
    INPUTDIR="/shared/physics/physdata/nuclear/Nuclear_Astro/EMMA/S1873/york/HistFiles/Runs_52829-52928.root"
fi
echo "Selected input ROOT file: $INPUTDIR"

#HISTNAME="h_excite_pid_gated"
HISTNAME="h_excite_PIdgated_1120keVgated"

if [ $HISTNAME == "h_excite_pid_gated" ]; then
    OUTPUTFILE="FittedEx_singleSpec"
elif [ $HISTNAME == "h_excite_PIdgated_1120keVgated" ]; then
    OUTPUTFILE="FittedEx_1120keVgated"
fi
echo "Selected excitation energy spectrum to be fit: $HISTNAME"

STATE_LIST=(0.35 1.745 2.788 2.794 2.866 3.735 4.433 5.334 5.431 6.033 7.362 7.42 7.96 7.982 8.155 8.664 9.857)
# Join array elements with commas into a single string argument: "0.35,1.745,2.788,..."
STATES_ARG=$(IFS=,; echo "${STATE_LIST[*]}")

g++ ExFit.cxx `root-config --cflags --libs` -o ExFit
./ExFit "$INPUTDIR" "$HISTNAME" "$OUTPUTFILE" "$STATES_ARG" "$FIXMEAN" "$FIXSIGMA"