#!/bin/zsh
# A/B check: runs 19 scenarios on an old host build and on build/host/koopa,
# and compares their logs and per-frame draw hashes. Every line should say
# "same" unless the change was meant to alter the picture or the game.
# usage: tools/perf/ab.sh OLDBIN OLDROMFS OUTDIR   (OLDROMFS may be romfs)
# keep an old build first: cp build/host/koopa /tmp/koopa.old
cd "$(dirname "$0")/../.."
mkdir -p build/host_save
cp tools/perf/states/hw.state tools/perf/states/w11.state build/host_save/
O=$1; OR=$2; D=$3; mkdir -p $D
run() { # bin romfs name args...
  b=$1; r=$2; n=$3; shift 3
  KOOPA_ANYSTATE=1 KOOPA_TEXSTAT=1 KOOPA_DRAWCOUNT=1 $b --romfs $r "$@" 2>&1 >/dev/null | grep -vE "us\b|ms\b|took" > $D/$n
}
for v in old new; do
  if [ $v = old ]; then B=$O; R=$OR; else B=./build/host/koopa; R=romfs; fi
  run $B $R hw.$v --frames 1500 --click "150:275;200" --load-state "200:hw.state" --keys "220:right,400:right+ks,430:right,600:left+ka,800:left,900:ks,940:right+ka,1000:right"
  run $B $R w11.$v --frames 2400 --click "150:275;200" --load-state "200:w11.state" --keys "220:right,400:right+ks,430:right,700:right+ks,720:right,1000:left+ka,1100:right,1500:right+ks,1530:right+ka,1800:left,2000:right+ks"
  run $B $R w11s.$v --frames 1200 --click "150:275;200" --load-state "200:w11.state" --save-state "600:ab_tmp2.state" --keys "220:right,400:right+ks,430:right,800:left+ka"
  run $B $R save.$v --frames 900 --click "150:275;200" --load-state "200:hw.state" --save-state "450:ab_tmp.state" --keys "220:right+ks,260:right,500:left+ka"
  for L in firstmenu mainmenu mapscreen w1l1 w1l3 w1l6 w2l3 w2l5 w3l2 w3l4 w4l2 w4l4 w5l1 w5l3 w5l4; do
    run $B $R $L.$v --frames 1000 --goto "5:$L" --keys "60:right,300:right+ks,330:right,500:left,700:right+ka"
  done
done
for f in $D/*.old; do n=${f%.old}; if cmp -s $f $n.new; then echo "same $(basename $n) ($(grep -c '^dc' $f) dc, $(grep '^dc' $f | awk '{print $NF}' | sort -u | wc -l) distinct)"; else echo "DIFF $(basename $n)"; fi; done
