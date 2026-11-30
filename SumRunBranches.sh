#!/bin/bash

declare -a FILE_LIST # array to hold file names
BRANCH_DIR=./BranchFiles

firstrun=52828
lastrun=52929

if [ $# -eq 0 ]; then 
  echo "usage $0 <first run> <last run>"
  exit
fi

if [ $# -eq 1 ]; then 
  firstrun=$1
  lastrun=$1
fi

if [ $# -eq 2 ]; then
  firstrun=$1
  lastrun=$2
fi

# summing on a run by run basis
for run in `seq $firstrun $lastrun` ; do
  if [[ -e $BRANCH_DIR/Sum_$run.root ]] ; then 
    echo "Sum_$run.root already exists!"
    continue 
  fi 

  echo "::: Summing subruns for $run ... "
  echo ""
  for file in "$BRANCH_DIR"/Data_"$run"_*; do

    FILE_LIST=(${FILE_LIST[@]} "$file")
    done

  # sum all subruns into single .root file
if [ ${#FILE_LIST[@]} -ne 0 ]; then
#echo "${#FILE_LIST[@]}   "
  echo "hadd -f $BRANCH_DIR/Sum_$run.root ${FILE_LIST[@]}"
  hadd -f $BRANCH_DIR/Sum_$run.root ${FILE_LIST[@]}

else
  if [ -e ${FILE_LIST[0]} ] ; then
  echo "cp ${FILE_LIST[0]} $BRANCH_DIR/Sum_$run.root"
  cp ${FILE_LIST[0]} $BRANCH_DIR/Sum_$run.root
  fi
fi
  # need to clear array after each loop 

  unset FILE_LIST
  echo ""
  echo "::: Summing subruns for $run ... [Done]"

done

# sum all individual runs together
echo "::: Summing All Runs :::"
  ./SumAllBranches.sh $firstrun $lastrun
echo "::: [DONE] :::"
