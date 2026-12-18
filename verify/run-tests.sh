#!/bin/sh
# Compare the C translation with the original 1969 program, frame by frame.
#
# verify/pdp7run runs the original machine code (verify/data/st.a7out) on a
# simulated PDP-7; verify/stdump runs the C code. Both print the game's
# variables and the display list after every pass of the main loop, for
# the same pushbuttons. Any difference in them fails the test.
#
# st.a7out was assembled from original/*.s with as7, the assembler of the
# pdp7-unix project (https://github.com/DoctorWkt/pdp7-unix):
#   perl tools/as7 --format=a7out -o st.a7out st1.s st2.s st3.s st4.s fop.s st5.s st6.s st7.s
#
# The poke files start the ship near other planets (moon, Mars, Jupiter...),
# so that the gravity of every kind of body gets tested.
set -e
cd "$(dirname "$0")"
D=data
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail=0
run() { # name frames buttons [pokes]
    ./pdp7run $D/st.a7out $D/st.syms "$2" "$3" $4 > "$T/o" 2>&1
    ./stdump "$2" "$3" $4 > "$T/c" 2>&1
    # the "frame N cycles C" lines differ: the C code counts cycles only roughly
    grep -v '^frame' "$T/o" > "$T/o2"; grep -v '^frame' "$T/c" > "$T/c2"
    if [ -s "$T/o2" ] && diff "$T/o2" "$T/c2" > "$T/d"; then
        printf '  ok    %-10s %5d frames\n' "$1" "$(grep -c '^frame' "$T/o")"
    else
        printf '  FAIL  %-10s first difference:\n' "$1"; head -4 "$T/d"; fail=1
    fi
}
echo "Space Travel: C translation vs. the original program"
run idle 6 /dev/null
for b in btn1 btn2 btn3 btn4 btn5 btn_travel; do run $b 3000 $D/$b.txt; done
for p in moon jupiter mars io saturn phobos; do run $p 2000 $D/btn_scn.txt $D/poke_$p.txt; done
for p in jupiter saturn moon; do run zoom-$p 1800 $D/btn_zoom.txt $D/poke_$p.txt; done
[ $fail = 0 ] && echo "all identical" || { echo "differences found"; exit 1; }
