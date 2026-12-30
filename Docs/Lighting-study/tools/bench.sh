# bench.sh <api> <w> <h> <mode> <views> <rounds> : old and new by turns
cd /d/Github/Engine/build/lighting
for r in $(seq $6); do
 ./base_study.exe $1 base/Runtime shots/x 0 $4 $5 $2 $3 | grep TIME | sed "s/^/OLD /"
 ./out_study.exe $1 work/Runtime shots/x 0 $4 $5 $2 $3 | grep TIME | sed "s/^/OFF /"
 ./out_study.exe $1 work/Runtime shots/x 32 $4 $5 $2 $3 | grep TIME | sed "s/^/NEW /"
done
