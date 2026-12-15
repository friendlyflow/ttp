#!/bin/sh
# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# runtests.sh: bash's tests/run-all, one test at a time (bash's make tests
# runs it in the source's tests folder with THIS_SH and BUILD_DIR set): each
# run-*'s output into BUILD_DIR/tests/results/NAME, for results.sh. Its temp
# files in BUILD_DIR/tests/tmp, not /tmp. Each test with the signals a
# detached run ignores (nohup's HUP, a background job's INT and QUIT) back to
# their defaults: bash's trap tests print what they inherit. And each in a
# mount namespace (bwrap) whose /bin and /usr/bin are a folder of links to
# the coreutils `cat` is of, sh (this machine's /bin/sh) and bash (the host's):
# the tests call /bin/echo, /bin/cat, ... and set PATH=/bin:/usr/bin, which
# this machine (NixOS) has not; sed grep awk diff cmp getconf there too. The
# same for gcc's bash and ttpc's.
set -u
R=$BUILD_DIR/tests/results
rm -rf "$R" "$BUILD_DIR/tests/tmp"; mkdir -p "$R" "$BUILD_DIR/tests/tmp"
TMPDIR=$BUILD_DIR/tests/tmp; export TMPDIR
PATH=.:$PATH; export PATH
# (as run-all: SHELLOPTS and BASHOPTS readonly in bash, not exported)
[ "${BASH_ENV+set}" = set ] && unset BASH_ENV
if [ "${BASH_VERSION+set}" = set ]; then export -n SHELLOPTS BASHOPTS; set +o posix
else unset SHELLOPTS BASHOPTS 2> /dev/null; fi
export THIS_SH BUILD_DIR
command -v bwrap > /dev/null || { echo "runtests.sh: no bwrap" >&2; exit 1; }
F=$BUILD_DIR/tests/fhs
rm -rf "$F"; mkdir -p "$F"
for f in "$(dirname "$(readlink -f "$(command -v cat)")")"/*; do ln -s "$f" "$F/"; done
ln -sfn "$(readlink -f /bin/sh)" "$F/sh"
ln -sfn "$(readlink -f "$(command -v bash)")" "$F/bash"
for t in sed grep awk diff cmp; do ln -sfn "$(command -v $t)" "$F/$t"; done
# (getconf the machine's glibc's, beside port.mk's locale (LOCALEDEF's): nix
# develop's PATH finds a cross glibc's first)
ln -sfn "$(dirname "$(readlink -f "$(command -v locale)")")/getconf" "$F/getconf"
# (`locale -a` lists the machine's locales, not LOCPATH's, where port.mk's
# PKG_LOCALES are: a locale in front that lists both; the tests ask it
# whether to run their zh_TW.big5, de_DE.UTF-8, fr_FR.ISO8859-1, ja_JP.SJIS)
L=$BUILD_DIR/tests/lbin
rm -rf "$L"; mkdir -p "$L"
cat > "$L/locale" << EOT
#!/bin/sh
if test "\$*" = -a; then { ls "\$LOCPATH"; "$(command -v locale)" -a; } | sort -u; exit 0; fi
exec "$(command -v locale)" "\$@"
EOT
chmod +x "$L/locale"
PATH=.:$L:$PATH
for x in run-*; do
    case $x in run-all|run-minimal|run-gprof|*.orig|*~) continue;; esac
    BASH_TSTOUT=$TMPDIR/bashtst-$x; export BASH_TSTOUT
    echo "$x"
    bwrap --dev-bind / / --ro-bind "$F" /bin --ro-bind "$F" /usr/bin -- \
        env --default-signal=HUP,INT,QUIT,TERM sh "$x" > "$R/$x" 2>&1 < /dev/null
    echo "exit $?" >> "$R/$x"
    rm -f "$BASH_TSTOUT"
done
exit 0
