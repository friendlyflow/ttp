{
  description = "ttp — the trust project: bare-metal RISC-V OS";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixpkgs-unstable";
    # (lane A-rust) rustc 1.99.1 with rustc-dev, pinned: src/rust/ffrx is a
    # rustc driver linked to this rustc's own librustc_driver, so a nixpkgs
    # update must not move it. The nixpkgs of the NixOS system the lane began
    # on (rustc 1.99.1 58cf8f9c3, cargo 1.99.1 there), not the flake's nixpkgs.
    nixpkgs-rust.url = "github:NixOS/nixpkgs/1fbe61b5b2777efca71359c92e61e1a638760997";
    raddebugger = {
      url = "github:EpicGamesExt/raddebugger";
      flake = false;
    };
    # glibc as released upstream, pinned by its narHash in flake.lock: the
    # source src/glibc translates into ff (not nixpkgs' glibc, which is
    # patched).
    glibc-src = {
      url = "https://ftp.gnu.org/gnu/glibc/glibc-2.44.tar.xz";
      flake = false;
    };
    # src/ports (wave C1b): each package's upstream tarball at a fixed
    # version, pinned by its narHash in flake.lock (not nixpkgs' .src, which
    # moves with a nixpkgs update), kept as the file (file+: port.mk
    # unpacks it)
    diffutils-src = {
      url = "file+https://ftp.gnu.org/gnu/diffutils/diffutils-3.12.tar.xz";
      flake = false;
    };
    gzip-src = {
      url = "file+https://ftp.gnu.org/gnu/gzip/gzip-1.14.tar.xz";
      flake = false;
    };
    tar-src = {
      url = "file+https://ftp.gnu.org/gnu/tar/tar-1.35.tar.xz";
      flake = false;
    };
    xz-src = {
      url = "file+https://github.com/tukaani-project/xz/releases/download/v5.8.4/xz-5.8.4.tar.xz";
      flake = false;
    };
    make-src = {
      url = "file+https://ftp.gnu.org/gnu/make/make-4.4.1.tar.gz";
      flake = false;
    };
    # (wave C2) zlib, which curl, git and perf link
    zlib-src = {
      url = "file+https://github.com/madler/zlib/releases/download/v1.3.2/zlib-1.3.2.tar.gz";
      flake = false;
    };
    # (wave C2) OpenSSL: libcrypto, libssl and the openssl program
    openssl-src = {
      url = "file+https://github.com/openssl/openssl/releases/download/openssl-3.5.8/openssl-3.5.8.tar.gz";
      flake = false;
    };
    # (wave C2) GMP, the base of nettle and GnuTLS
    gmp-src = {
      url = "file+https://ftp.gnu.org/gnu/gmp/gmp-6.3.0.tar.bz2";
      flake = false;
    };
    # (wave C2) libtasn1 and nettle, which GnuTLS builds on (nettle on GMP)
    libtasn1-src = {
      url = "file+https://ftp.gnu.org/gnu/libtasn1/libtasn1-4.21.0.tar.gz";
      flake = false;
    };
    nettle-src = {
      url = "file+https://ftp.gnu.org/gnu/nettle/nettle-3.10.2.tar.gz";
      flake = false;
    };
    # NIST's SHA test vectors (CAVP, byte-oriented: SHA-1 and SHA-2's short
    # and long messages), which src/ports/openssl's check runs openssl dgst
    # of gcc's and ttpc's on (the zip unpacked: its .rsp files)
    nist-shavs = {
      url = "https://csrc.nist.gov/CSRC/media/Projects/Cryptographic-Algorithm-Validation-Program/documents/shs/shabytetestvectors.zip";
      flake = false;
    };
  };

  outputs = { self, nixpkgs, nixpkgs-rust, raddebugger, glibc-src, diffutils-src, gzip-src, tar-src, xz-src, make-src, zlib-src, openssl-src, nist-shavs, gmp-src, libtasn1-src, nettle-src }:
    let
      systems = [ "x86_64-linux" "aarch64-linux" "x86_64-darwin" "aarch64-darwin" ];
      forAllSystems = f: nixpkgs.lib.genAttrs systems (system: f {
        pkgs = import nixpkgs { inherit system; };
      });

      # Cross toolchain targeting bare-metal RISC-V, providing the
      # `riscv64-none-elf-gcc` / `-objdump` binaries src/os expects.
      toolchain = pkgs: with pkgs.pkgsCross.riscv64-embedded.buildPackages; [
        gcc
        binutils
      ];

      # GNU as for the other targets ttpc assembles for: the twins of the
      # ff programs it checks its encodings against.
      twins = pkgs: with pkgs.pkgsCross; [
        x86_64-embedded.buildPackages.binutils
        aarch64-embedded.buildPackages.binutils
        arm-embedded.buildPackages.binutils
      ];

      # glibc for riscv64 Linux, built from glibc-src (src/glibc): the
      # cross gcc and binutils of riscv64-unknown-linux-gnu, the kernel's
      # headers, what glibc's build needs, and clang (unwrapped: its .i are
      # already preprocessed, and the wrapper's host flags are no riscv64
      # flags) to read its C as a tree.
      #
      # glibc's gcc is named by its major version (gcc 16, 16.2.0 today) on
      # every target, never nixpkgs' default gcc: the reference build's
      # build.log holds the compiler's store path, and src/glibc/mki.pl
      # runs those commands again for every .i, so a nixpkgs update that
      # moved the default (as 15.2 -> 16.2 did) must not change it
      # silently. `make -C src/glibc gcroots` keeps these alive in nix gc.
      glibcGcc = pkgs: cross: pkgs.pkgsCross.${cross}.buildPackages.gcc16;
      glibcTools = pkgs: with pkgs; [
        (glibcGcc pkgs "riscv64")
        pkgsCross.riscv64.buildPackages.binutils
        # the same for aarch64 and x86_64 (GTARGET in src/glibc): glibc's
        # soft-fp for long double on those targets, from their own build
        pkgsCross.aarch64-multiplatform.buildPackages.binutils
        pkgsCross.gnu64.buildPackages.binutils
        # arm (32-bit, hard-float EABI): all of glibc for armv7l
        (glibcGcc pkgs "armv7l-hf-multiplatform")
        pkgsCross.armv7l-hf-multiplatform.buildPackages.binutils
        bison
        python3
        llvmPackages.clang-unwrapped
      ];

      # RAD Debugger, built from source with upstream's build.sh. Its Linux
      # port is x86_64-only (hand-written BLAKE3 asm, -msse2/-mcx16).
      raddbg = pkgs: pkgs.clangStdenv.mkDerivation {
        pname = "raddbg";
        version = "unstable-${raddebugger.lastModifiedDate}";
        src = raddebugger;

        nativeBuildInputs = with pkgs; [ pkg-config llvmPackages.bintools makeWrapper ];
        buildInputs = with pkgs; [
          freetype
          libx11
          libxext
          libxfixes
          libxrandr
          libGL
        ];

        buildPhase = ''
          runHook preBuild
          bash build.sh raddbg release
          runHook postBuild
        '';

        installPhase = ''
          runHook preInstall
          install -Dm755 build/raddbg $out/bin/raddbg
          # Message boxes and the file picker shell out to zenity.
          wrapProgram $out/bin/raddbg --prefix PATH : ${pkgs.lib.makeBinPath [ pkgs.zenity ]}
          runHook postInstall
        '';

        meta.platforms = [ "x86_64-linux" ];
      };
      isX86Linux = pkgs: pkgs.stdenv.hostPlatform.system == "x86_64-linux";

      # (lane A-rust) the pinned rustc and its cargo, first in PATH; RUST_FFRX
      # is the rustc ffrx is built against (its sysroot holds rustc-dev)
      rustPkgs = pkgs: nixpkgs-rust.legacyPackages.${pkgs.stdenv.hostPlatform.system};
      rustTools = pkgs: [ (rustPkgs pkgs).rustc (rustPkgs pkgs).cargo ];
    in
    {
      devShells = forAllSystems ({ pkgs }: {
        default = pkgs.mkShell {
          packages = (toolchain pkgs) ++ (twins pkgs) ++ (with pkgs; [
            gnumake
            qemu # qemu-system-riscv64 for `make os-test`, qemu-<arch> for the programs
            # src/compiler/gen/mkff.pl generates test.ff; c2ff.pl reads the ASTs
            # of glibc with JSON::XS (80 times faster than core JSON::PP); the host
            # tools are profiled with Devel::NYTProf (perl -d:NYTProf, nytprofhtml)
            (perl.withPackages (p: [ p.JSONXS p.DevelNYTProf ]))
            fish
            # profiling and debugging ttpc where it runs natively (the host
            # builds): perf samples it, gdb looks inside
            perf
            gdb
            # the dev C of the tools under valgrind (src/compiler's tools-dev-valgrind)
            valgrind
            lazygit # git in the terminal
            lzip # src/ports: bc's tarball is a .tar.lz
            dejagnu # src/ports: findutils' tests of find, xargs and locate (runtest)
          ]) ++ (glibcTools pkgs) ++ pkgs.lib.optional (isX86Linux pkgs) (raddbg pkgs)
            ++ (rustTools pkgs);

          # For src/glibc: the pinned source, the kernel's headers, and the
          # cross gcc without nixpkgs' wrapper (which would add nixpkgs'
          # own glibc to every compile).
          GLIBC_SRC = "${glibc-src}";
          GLIBC_HEADERS = "${pkgs.pkgsCross.riscv64.linuxHeaders}/include";
          GLIBC_CC = "${(glibcGcc pkgs "riscv64").cc}/bin/riscv64-unknown-linux-gnu-gcc";
          GLIBC_HEADERS_aarch64 = "${pkgs.pkgsCross.aarch64-multiplatform.linuxHeaders}/include";
          GLIBC_CC_aarch64 = "${(glibcGcc pkgs "aarch64-multiplatform").cc}/bin/aarch64-unknown-linux-gnu-gcc";
          GLIBC_HEADERS_x86_64 = "${pkgs.pkgsCross.gnu64.linuxHeaders}/include";
          GLIBC_CC_x86_64 = "${(glibcGcc pkgs "gnu64").cc}/bin/x86_64-unknown-linux-gnu-gcc";
          GLIBC_HEADERS_arm = "${pkgs.pkgsCross.armv7l-hf-multiplatform.linuxHeaders}/include";
          GLIBC_CC_arm = "${(glibcGcc pkgs "armv7l-hf-multiplatform").cc}/bin/armv7l-unknown-linux-gnueabihf-gcc";
          # For src/cxx (C++ in ff, lane A-cxx): g++ of those same gcc 16
          # derivations, with libstdc++ (libstdc++.a, its headers): the
          # outside reference of the C++ tests (`make gcroots` keeps them)
          GXX = "${(glibcGcc pkgs "riscv64").cc}/bin/riscv64-unknown-linux-gnu-g++";
          GXX_aarch64 = "${(glibcGcc pkgs "aarch64-multiplatform").cc}/bin/aarch64-unknown-linux-gnu-g++";
          GXX_x86_64 = "${(glibcGcc pkgs "gnu64").cc}/bin/x86_64-unknown-linux-gnu-g++";
          GXX_arm = "${(glibcGcc pkgs "armv7l-hf-multiplatform").cc}/bin/armv7l-unknown-linux-gnueabihf-g++";
          C2FF_CLANG = "${pkgs.llvmPackages.clang-unwrapped}/bin/clang";
          # For src/libgcc (libgcc in ff): the C library's headers gcc's own
          # libgcc was built with (nixpkgs' glibc for the target, its
          # --with-native-system-header-dir), which the reference libgcc
          # (src/glibc's libgcc-ref) is built with too
          LIBGCC_HEADERS = "${pkgs.pkgsCross.riscv64.glibc.dev}/include";
          LIBGCC_HEADERS_aarch64 = "${pkgs.pkgsCross.aarch64-multiplatform.glibc.dev}/include";
          LIBGCC_HEADERS_x86_64 = "${pkgs.pkgsCross.gnu64.glibc.dev}/include";
          LIBGCC_HEADERS_arm = "${pkgs.pkgsCross.armv7l-hf-multiplatform.glibc.dev}/include";
          # For src/ports (programs of the outside world in ff): each
          # package's source as this nixpkgs has it, upstream's tarball
          SED_SRC = "${pkgs.gnused.src}";
          GREP_SRC = "${pkgs.gnugrep.src}";
          BC_SRC = "${pkgs.bc.src}";
          GAWK_SRC = "${pkgs.gawk.src}";
          FINDUTILS_SRC = "${pkgs.findutils.src}";
          COREUTILS_SRC = "${pkgs.coreutils.src}";
          DIFFUTILS_SRC = "${diffutils-src}";
          GZIP_SRC = "${gzip-src}";
          TAR_SRC = "${tar-src}";
          XZ_SRC = "${xz-src}";
          MAKE_SRC = "${make-src}";
          ZLIB_SRC = "${zlib-src}";
          OPENSSL_SRC = "${openssl-src}";
          NIST_SHAVS = "${nist-shavs}";
          GMP_SRC = "${gmp-src}";
          LIBTASN1_SRC = "${libtasn1-src}";
          NETTLE_SRC = "${nettle-src}";
          # (GnuTLS, on nettle, GMP and libtasn1, and curl, on OpenSSL and
          # zlib: fetched here by nixpkgs' tarball hashes, not as flake
          # inputs, so that flake.lock stays as it is)
          GNUTLS_SRC = "${pkgs.fetchurl { url = "https://www.gnupg.org/ftp/gcrypt/gnutls/v3.8/gnutls-3.8.13.tar.xz"; hash = "sha256-/+2Owb8JwkJtTxSq43feR1O1PlN9aF5gTpmosWypyX4="; }}";
          # (GnuTLS's configure stops without a pkg-config: one by its path, not
          # in the shell's packages (whose hook would show every port's
          # configure the shell's .pc files); src/ports/gnutls gives it an
          # empty PKG_CONFIG_LIBDIR, its dependencies by explicit flags)
          TTP_PKG_CONFIG = "${pkgs.pkg-config-unwrapped}/bin/pkg-config";
          CURL_SRC = "${pkgs.fetchurl { url = "https://curl.se/download/curl-8.22.0.tar.xz"; hash = "sha256-9+866KIuUh8omAP+k1Q+tkwym1iqc6niJN/ZFaKl9Pc="; }}";
          # (bash 5.3, its tarball by nixpkgs' bash.src hash, without nixpkgs'
          # upstream patch levels, the same for gcc's build and ttpc's)
          GNUBASH_SRC = "${pkgs.fetchurl { url = "https://ftp.gnu.org/gnu/bash/bash-5.3.tar.gz"; hash = "sha256-DVzYaWX4aaJs9k9Lcb57lvkKO6iz104n6OnZ1VUPMbo="; }}";
          # the locales a package's tests ask for, made by a localedef of
          # glibc 2.44 (the reference's version; its own localedef is a
          # dynamic program of that build's, not runnable here)
          LOCALEDEF = "${pkgs.glibc.bin}/bin/localedef";
          # (lane A-rust) the pinned rustc, unwrapped: ffrx's sysroot
          RUST_FFRX = "${(rustPkgs pkgs).rustc.unwrapped}";

          # `nix develop` always starts bash; drop into fish instead.
          # Guard against re-exec loops and non-interactive invocations
          # (e.g. `nix develop -c make`).
          shellHook = ''
            if [ -z "$IN_NIX_FISH" ] && [ -t 1 ]; then
              export IN_NIX_FISH=1
              exec fish
            fi
          '';
        };
      });

      packages = forAllSystems ({ pkgs }: {
        default = pkgs.stdenv.mkDerivation {
          pname = "ttp";
          version = "0.1.0";
          src = ./.;

          nativeBuildInputs = (toolchain pkgs) ++ (with pkgs; [
            gnumake
          ]);

          buildPhase = "make os";

          installPhase = ''
            mkdir -p $out
            cp build/os/os.elf $out/
          '';
        };
      } // pkgs.lib.optionalAttrs (isX86Linux pkgs) {
        raddbg = raddbg pkgs;
      });
    };
}
