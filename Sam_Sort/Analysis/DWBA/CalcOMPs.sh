#!/bin/bash

g++ CalcOMP_for_A3Proj.cxx -o OMPA3proj

# The projectile is the A=3 nucleus and the target is the heavy nucleus
ZPROJ=1 # Must be either 1 or 2 as GDP08 was examined for 3He and 3H projectiles
ZTARGET=10
ATARGET=21
A3PROJENERGY=3.3 # MeV --> The energy of the A=3 projectile in the lab frame

./OMPA3proj $ZPROJ $ZTARGET $ATARGET $A3PROJENERGY

echo "========================================================================================="

g++ CalcOMP_for_7LiProj.cxx -o OMP7Liproj
# The 7Li is the projectile incident on the heavy target
ZTARGET=8
ATARGET=17
LiPROJENERGY=28.8 # MeV --> The energy of the 7Li projectile in the lab frame

./OMP7Liproj $ZTARGET $ATARGET $LiPROJENERGY

echo "========================================================================================="

g++ CalcOMP_for_4HeProj.cxx -o OMP4Heproj
# The 4He is the projectile incident on the heavy target
ZTARGET=8
ATARGET=17
HePROJENERGY=1.0 # MeV --> The energy of the 4He projectile in the lab frame           Cameron used 28.8 MeV here (energy of 7Li projectile)

./OMP4Heproj $ZTARGET $ATARGET $HePROJENERGY
