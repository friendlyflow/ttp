#!/bin/sh
# slottest.sh: slot.sh hands its slots out first come, first served
# (make slot-check), each case in a folder of the test's own (TTP_SLOTS):
#   1. One slot: a holder H takes it and keeps it until the file go1
#      exists; then A, B, X, C, D and E ask for it in that order, each once
#      the one before holds its ticket. X is killed while it waits: its
#      ticket is held no more, and the queue goes on past it. Then go1: the
#      slot must have gone to H A B C D E, in that order.
#   2. Two slots, a holder on each; then P, which may use slot 1 only
#      (TTP_NSLOTS=1, as the ports-check's steps leave slot 3 to the
#      lanes), and Q (2 slots). Slot 2 comes free: Q must get it while P
#      still waits; then slot 1 comes free and goes to P.
#   3. The same, but slot 1 comes free first: it goes to P, the older,
#      not to Q (P keeps it); Q gets slot 2 when it comes free.
#   4. One slot, a holder, a waiter W1 with its ticket; then slotq/next
#      is emptied (as a full disk could leave it): W2's ticket must still
#      come after W1's, so the slot goes to W1, then W2.
# No ticket may be left after a case. Each command takes its slot in a
# scope of its own, as any slot.sh command does; together they use a few
# MB.
set -u
slot="sh $(dirname "$0")/slot.sh"
unset TTP_SLOT TTP_PCSLOT TTP_SLOTLOG 2> /dev/null
d=
trap 'test -n "$d" && { touch "$d/go1" "$d/go2" "$d/goP"; wait; rm -rf "$d"; }' EXIT
fail() { echo "slottest: $*"; exit 1; }
# a folder for a case; no heat brake (a sensor file that reads cold)
fresh() {
    test -n "$d" && rm -rf "$d"
    d=$(mktemp -d "${TMPDIR:-/tmp}/slottest.XXXXXX") || exit 1
    echo 20000 > "$d/heat"; TTP_SLOTS=$d; TTP_HEATFILE=$d/heat; export TTP_SLOTS TTP_HEATFILE
}
# until COND holds (10 s at most)
until10() { k=0; while ! eval "$1"; do k=$((k + 1)); test $k -le 100 || fail "$2"; sleep 0.1; done; }
tickets() { ls "$d/slotq" 2> /dev/null | grep -c '^[0-9]'; }
got() { tr -d '\n' 2> /dev/null < "$d/order"; }
# NSLOTS NAME GOFILE: a command that writes its name, then holds its slot until GOFILE exists
holder() { TTP_NSLOTS=$1 $slot sh -c 'echo "$2" >> "$1/order"; while ! test -e "$1/$3"; do sleep 0.1; done' holder "$d" "$2" "$3" 2> /dev/null & }
# NSLOTS NAME: a command that writes its name and ends
waiter() { TTP_NSLOTS=$1 $slot sh -c 'echo "$2" >> "$1/order"; sleep 0.2' waiter "$d" "$2" 2> /dev/null & }

fresh
holder 1 H go1
until10 'test "$(got)" = H' "case 1: the holder never got the slot"
until10 'test $(tickets) -eq 0' "case 1: the holder's ticket was left"
n=0
for w in A B X C D E; do
    waiter 1 $w
    test $w = X && x=$!
    n=$((n + 1)); until10 'test $(tickets) -eq $n' "case 1: the queue never held $n tickets"
done
kill -9 $x; wait $x 2> /dev/null
touch "$d/go1"; wait
test "$(got)" = HABCDE || fail "case 1: the slot went to $(got), not HABCDE"
test $(tickets) -eq 0 || fail "case 1: tickets left: $(ls "$d/slotq" | tr '\n' ' ')"

for c in 2 3; do
    fresh
    holder 2 1 go1; until10 'test "$(got)" = 1' "case $c: the first holder never got slot 1"
    holder 2 2 go2; until10 'test "$(got)" = 12' "case $c: the second holder never got slot 2"
    # (in case 3 P keeps slot 1 until goP: Q must wait for slot 2, not take 1 after P)
    if test $c = 2; then waiter 1 P; else holder 1 P goP; fi; until10 'test $(tickets) -eq 1' "case $c: P never took its ticket"
    waiter 2 Q; until10 'test $(tickets) -eq 2' "case $c: Q never took its ticket"
    if test $c = 2; then
        touch "$d/go2"; until10 'test "$(got)" = 12Q' "case 2: slot 2 went to $(got) (12Q wanted: Q passes P, which may not use it)"
        sleep 1.5; test "$(got)" = 12Q || fail "case 2: P ran before slot 1 came free: $(got)"
        touch "$d/go1"; until10 'test "$(got)" = 12QP' "case 2: slot 1 never went to P: $(got)"
    else
        touch "$d/go1"; until10 'test "$(got)" = 12P' "case 3: slot 1 went to $(got) (12P wanted: Q may not pass P for it)"
        sleep 1.5; test "$(got)" = 12P || fail "case 3: Q ran before slot 2 came free: $(got)"
        touch "$d/go2"; until10 'test "$(got)" = 12PQ' "case 3: slot 2 never went to Q: $(got)"
        touch "$d/goP"
    fi
    wait
    test $(tickets) -eq 0 || fail "case $c: tickets left: $(ls "$d/slotq" | tr '\n' ' ')"
done
fresh
holder 1 H go1; until10 'test "$(got)" = H' "case 4: the holder never got the slot"
waiter 1 1; until10 'test $(tickets) -eq 1' "case 4: W1 never took its ticket"
: > "$d/slotq/next"
waiter 1 2; until10 'test $(tickets) -eq 2' "case 4: W2 never took its ticket (or took W1's number: $(ls "$d/slotq" | tr '\n' ' '))"
touch "$d/go1"; wait
test "$(got)" = H12 || fail "case 4: the slot went to $(got), not H12"
test $(tickets) -eq 0 || fail "case 4: tickets left: $(ls "$d/slotq" | tr '\n' ' ')"
echo "slottest: first come, first served past a killed waiter; a waiter of 2 slots passes one of 1 for slot 2 only; numbers go on past an empty next"
