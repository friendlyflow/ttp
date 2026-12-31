#!/bin/sh
# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# cargo's RUSTC_WRAPPER for a cargo program in ff (rg): cargo runs it as
# `rgwrap.sh RUSTC ARGS`. A crate cargo compiles for the target (--target,
# --emit=dep-info,...) goes to ffrx ($FFRX, with FFRX_STORE_DIR, FFRX_STORES,
# FFRX_OUT ... from the environment, and RUSTC_BOOTSTRAP=1 for it only, as
# the build scripts see no RUSTC_BOOTSTRAP in either build), which compiles
# a library as rustc does and stores its THIR; of the bin ffrx writes the
# tree only, and rustc then builds it for cargo. All else goes to rustc: the
# host's crates (build scripts, proc macros), cargo's probes (--print) and
# the build scripts' (anyhow's --emit=metadata).
r=$1; shift
case " $* " in *" --target "*" --emit=dep-info,"*|*" --emit=dep-info,"*" --target "*) ;; *) exec "$r" "$@";; esac
case " $* " in *" --crate-type bin "*) env RUSTC_BOOTSTRAP=1 "$FFRX" "$@" && exec "$r" "$@";; *) exec env RUSTC_BOOTSTRAP=1 "$FFRX" "$@";; esac
