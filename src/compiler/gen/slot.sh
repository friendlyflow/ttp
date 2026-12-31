#!/bin/sh
# slot.sh — runs a heavy command (c2ff, ttpc on a big input, qemu, a glibc
# or package build) in one of the machine's shared slots, so that the lanes
# working at once never run more than three such commands together: the
# machine has 32 GB and no swap. A slot is a lock, ~/.cache/ttp/slot.N
# (N = 1..3), held with flock while the command runs; the first free one is
# taken, and when none is free it waits for one.
#
#   sh slot.sh [-n] [-v KB] [-t SECONDS] CMD ARG...
#
# -v caps the command's memory (ulimit -v, in KB: 4000000 for most, 8000000
# for qemu-arm), -t its time (timeout). -n runs a small command (a tenth of
# a second, little memory: ttpc on one asm part) under those caps but in no
# slot: on 2026-10-31 asm-check's 368 x86_64 parts waited 5419 s of their
# step's 6107 s for slots the long steps held, to run 0.1 s each. A command that is already in a slot
# (TTP_SLOT set, as slot.sh sets it for what it runs) takes no second one.
# TTP_SLOTS (the folder) and TTP_NSLOTS (3) change the slots. With
# TTP_SLOTLOG set, each command that takes a slot adds a line to that file:
# the seconds it waited for one, and the command.
#
# ulimit -v caps one process, never their sum, and what a slotted command
# starts runs in that slot without a lock of its own: on 2026-10-20 a make
# that called itself without end froze the machine, which has no swap. So a
# command that takes a slot also runs in a systemd user scope of its own,
# capped at TTP_SCOPEMAX (8G), inside the slice ttp.slice, capped at
# TTP_SLICEMAX (18G) for all slots together. Past a cap the kernel kills that
# command and what it started, not the desktop. Nesting past TTP_MAXDEPTH (8)
# stops with a message: a command that calls itself without end.

set -u
depth=$(( ${TTP_DEPTH:-0} + 1 ))
if test "$depth" -gt "${TTP_MAXDEPTH:-8}"; then
    echo "slot.sh: nested $depth deep, past TTP_MAXDEPTH: does a command call itself without end? $*" | cut -c1-300 >&2
    exit 3
fi
TTP_DEPTH=$depth; export TTP_DEPTH
mem= secs= noslot=
while test $# -gt 0; do
    case $1 in
        -v) mem=$2; shift 2 ;;
        -t) secs=$2; shift 2 ;;
        -n) noslot=1; shift ;;
        --) shift; break ;;
        *) break ;;
    esac
done
test $# -gt 0 || { echo "usage: slot.sh [-n] [-v KB] [-t SECONDS] CMD ARG..." >&2; exit 2; }
# -n with no -v is capped at TTP_NMAX (4000000 KB): such a command runs in no
# slot and no scope, so nothing else holds it. On 2026-11-25 a slot.sh -n
# with no -v (a new ff2c) grew to 23 GB, the kernel killed it, and systemd
# then stopped the whole terminal unit: every agent and every run with it.
test -n "$noslot" && test -z "$mem" && mem=${TTP_NMAX:-4000000}

# A timed command runs in a session of its own (setsid); when it ends, at its
# timeout or not, what is left of that session is killed. A process group is
# not enough: glibc's test driver forks the test into a group of its own
# (setpgid), and on 2026-10-22 such a child, reparented when timeout killed
# its qemu, ran 18 minutes past its timeout at full CPU. (pgrep -s 0: the
# processes of the session; $$ is the sh that waits.)
timed='t=$1; shift; timeout "$t" "$@"; s=$?
    for p in $(pgrep -s 0); do test "$p" = $$ || kill -9 "$p" 2> /dev/null; done
    exit $s'

run() {
    test -n "$mem" && { ulimit -v "$mem" || exit 2; }
    if test -n "$secs"; then exec setsid -w sh -c "$timed" timed "$secs" "$@"; else exec "$@"; fi
}

# the scope of a command that takes a slot: its own cap, in ttp.slice, whose
# cap covers all slots (set once, persistent in ~/.config/systemd/user.control)
scoped() {
    if command -v systemd-run > /dev/null && systemctl --user show-environment > /dev/null 2>&1; then
        if test "$(systemctl --user show ttp.slice -p MemoryMax --value 2> /dev/null)" = infinity; then
            systemctl --user set-property ttp.slice MemoryMax="${TTP_SLICEMAX:-18G}" MemorySwapMax=0 2> /dev/null
        fi
        test -n "$mem" && { ulimit -v "$mem" || exit 2; }
        # (timed inside the scope; systemd-run would read the $ of a command
        # as its environment variables, and $$ as $)
        test -n "$secs" && set -- setsid -w sh -c "$timed" timed "$secs" "$@"
        set -- systemd-run --user --scope --quiet --collect --expand-environment=no --slice=ttp.slice \
            -p MemoryMax="${TTP_SCOPEMAX:-8G}" -p MemorySwapMax=0 -- "$@"
        exec "$@"
    fi
    echo "slot.sh: no systemd user session, so no memory scope: $*" | cut -c1-200 >&2
    run "$@"
}

test -n "${TTP_SLOT:-}" && run "$@"
test -n "$noslot" && run "$@"

# The heat brake. The spare SSD (label ttpdata, a Samsung 980 without a
# heatsink) locked up on 2026-11-11 after hours of heavy writes with its
# controller at about 85 °C. Before a command takes a slot, its hottest
# sensor is read; at TTP_HEATSTOP (78) °C or more the command waits until it
# is below TTP_HEATGO (70) °C. What already runs goes on; a small command
# (-n) and a nested one never wait. With no sensor there is no brake.
# TTP_HEATFILE names one file to read instead (millidegrees), for a test.
heat() {
    if test -n "${TTP_HEATFILE:-}"; then
        h=$(cat "$TTP_HEATFILE" 2> /dev/null) || return 1
    else
        d=$(readlink -f /dev/disk/by-label/ttpdata 2> /dev/null) || return 1
        d=$(basename "$d" | sed 's/n[0-9]*p[0-9]*$//')
        h=0
        for f in /sys/class/nvme/"$d"/hwmon*/temp*_input; do
            test -r "$f" || continue
            v=$(cat "$f") && test "$v" -gt "$h" && h=$v
        done
        test "$h" -gt 0 || return 1
    fi
    echo $((h / 1000))
}
brake() {
    t=$(heat) || return 0
    test "$t" -ge "${TTP_HEATSTOP:-78}" || return 0
    echo "slot.sh: the SSD is at $t °C, waiting until it is below ${TTP_HEATGO:-70} °C" >&2
    while t=$(heat) && test "$t" -ge "${TTP_HEATGO:-70}"; do sleep 5 8>&-; done
    echo "slot.sh: the SSD is at $t °C, going on" >&2
}

dir=${TTP_SLOTS:-$HOME/.cache/ttp}
n=${TTP_NSLOTS:-3}
mkdir -p "$dir"
waited=
start=$(date +%s)
# The ports-check that holds the lock (TTP_PCSLOT set) has one more slot,
# slot.pc, that no lane takes: on 2026-11-19 its steps waited 4.4 h for slots
# while four lanes held the three. It tries that one first.
take() {
    s=$1; shift
    exec 9>> "$dir/slot.$s"
    if flock -n 9; then
        rm -f "$me"; exec 8>&-
        test -n "$waited" && echo "slot.sh: got slot $s" >&2
        test -n "${TTP_SLOTLOG:-}" && echo "$(( $(date +%s) - start )) $*" | cut -c1-200 >> "$TTP_SLOTLOG"
        TTP_SLOT=$s; export TTP_SLOT
        scoped "$@"
    fi
    exec 9>&-
}
# First come, first served. Every waiter used to try the slots once a
# second, and the first to try after one came free got it, however long
# the others had waited: with four lanes and the ports-check waiting for
# three slots, one command could wait through many that came after it.
# Now a command takes a ticket, a number one past the last one handed
# out, as the file slotq/NUMBER.N (N its count of slots, TTP_NSLOTS) that
# it holds a lock on while it waits. It tries slot i only while no older
# ticket that is still held has an N of i or more: the ports-check's steps
# (TTP_NSLOTS=2) leave slot 3 to the lanes, so a lane may pass them for
# slot 3, never for 1 or 2, and none passes an older lane. A waiter that
# was killed holds its lock no more, so the next one to look removes its
# ticket. (slot.pc is still tried first, by the ports-check alone: the
# queue is for slots 1 to N.) A command that finds a slot at once takes a
# ticket too, for the moment it looks. slotq/lock is held while a ticket
# is handed out or the queue is read; slotq/next is the last number handed
# out, and where it is no number (a full disk) the highest ticket in slotq
# counts. Where no ticket can be made at all, the command waits as before,
# outside the queue.
q=$dir/slotq me=
# the number of a ticket's name, without its leading zeros
num() { b=${1##*/}; b=${b%%.*}; case $b in ''|*[!0-9]*) b=0 ;; esac; b=${b#"${b%%[!0]*}"}; echo ${b:-0}; }
if mkdir -p "$q" 2> /dev/null && true 2> /dev/null >> "$q/lock"; then
    exec 7>> "$q/lock"; flock 7
    t=$(cat "$q/next" 2> /dev/null); case $t in ''|*[!0-9]*) t=0 ;; esac
    for f in "$q"/[0-9]*; do test -e "$f" || continue; b=$(num "$f"); test "$b" -gt "$t" && t=$b; done
    t=$((t + 1))
    { echo $t > "$q/next.$$" && mv "$q/next.$$" "$q/next"; } 2> /dev/null || rm -f "$q/next.$$"
    me=$q/$(printf %012d $t).$n
    if true 2> /dev/null > "$me"; then exec 8> "$me"; flock -n 8; else me=; fi
    exec 7>&-
fi
# lo: the first slot this command may try, one past the highest N of an
# older ticket still held
lowest() {
    lo=1
    test -n "$me" || return 0
    exec 7>> "$q/lock"; flock 7
    for f in "$q"/[0-9]*; do
        test "$f" = "$me" && break
        test -e "$f" || continue
        if flock -n "$f" true 8>&- 7>&-; then rm -f "$f"; continue; fi
        k=${f##*.}; case $k in ''|*[!0-9]*) k=$n ;; esac
        test $((k + 1)) -gt $lo && lo=$((k + 1))
    done
    exec 7>&-
}
while :; do
    brake
    test -n "${TTP_PCSLOT:-}" && take pc "$@"
    lowest
    i=$lo
    while test $i -le $n; do
        take $i "$@"
        i=$((i + 1))
    done
    test -n "$waited" || { echo "slot.sh: all $n slots busy, waiting" >&2; waited=1; }
    sleep 1 8>&-
done
