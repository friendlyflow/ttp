#!/usr/bin/env perl
# tests.pl — glibc's own tests of an area (tests-ref in the Makefile): what
# glibc's build made of them, each one's run of gcc's build and of ttpc's
# against each other, and the table of all of them.
#
#   perl tests.pl mk <obj dir> <area> <pattern> > TBUILD/area.mk
#       the area's tests (the programs named <pattern>, a shell glob, that
#       the area's log links; or that its build failed to make), the
#       objects each is linked from (TOBJS_<test>: the area's own, without
#       glibc's startup, a shared module of its own as its object; TFILES_<test>
#       their files, x.o or x.os) and the libraries of glibc it is linked with
#       (TLIBS_<test>: libm, ... as their static libraries), the objects of
#       libsupport (SUPPORT), all relative to the obj dir, without .o
#   perl tests.pl why <log>
#       the line of a step's log that says why it failed
#   perl tests.pl locales <area Makefile>
#       the locales glibc's make check makes for the area's tests (its
#       LOCALES, gen-locales.mk's), one per line
#   perl tests.pl run <dir> <test> <input> [NAME=VALUE...] <slot command> -- <qemu> <cpu>... [-- <arg>...]
#       runs dir/test.ref (gcc's) and dir/test-prog (ttpc's) on each cpu
#       (qemu -cpu; natively where <qemu> is native, its cpu native), in
#       dir/test.run, stdin from <input>, each with the environment
#       variables NAME=VALUE (glibc's run-program-env: its LOCPATH,
#       GCONV_PATH, LC_ALL=C; and the test's own), its arguments the args
#       (where make check runs it so, through a script), and prints the
#       result: "equal: ..." where every run exits with the same status
#       and prints the same (stdout and stderr), else "differ: ..."
#       (an address printed, 0x and 6 hex digits or more, compares as any
#       other, and so does one of 5 in a line where the other side has one,
#       or on riscv64 (qemu-riscv64) where both sides have one there, code
#       addresses of programs that low: tst-sigcontext-get_pc's backtrace:
#       where a build puts its stack or heap is its own; the
#       program's name, test.ref or test-prog, as the test's; a temporary
#       file's random XXXXXX in a line that differs only there; in string
#       and wcsmbs the header line of the implementations, the same names in
#       another order)
#   perl tests.pl table <area> <target> <dir> <test>...
#       the table of dir/<test>.result: a line of counts, then a line per test
#
# A test's status is glibc's: 0 PASS, 77 UNSUPPORTED, anything else FAIL.
#
# A host tool (core Perl only).
use strict;
use warnings;
use Cwd ();

my $cmd = shift @ARGV // '';

if ($cmd eq 'mk') {
    my ($obj, $area, $pat) = @ARGV;
    my $real = Cwd::abs_path($obj);
    (my $re = $pat) =~ s/([^\w*?])/\\$1/g;
    $re =~ s/\*/[^\/\\s]*/g;
    $re =~ s/\?/[^\/\\s]/g;
    my $o = qr{(?:\Q$obj\E|\Q$real\E)};
    my (%tests, %objs, %files, %libs, %broken, %made);
    open my $log, '<', "$obj/$area.log" or die "tests: cannot open $obj/$area.log: $!\n";
    my @lines = <$log>;
    close $log;
    # (an object the area's log or build.log makes of others, not of a source: a
    # relocatable link, gcc -r -o csu/crt1-2.0.o csu/start.o ..., its inputs;
    # strip -o libio/stdio-stripped.o libio/stdio.o, its input: a test's
    # objects are theirs (libio's tst-stderr-compat, tst-fopen-compat,
    # tst-stdio-static), glibc's startup (csu/) left out as crt1's)
    my @made = @lines;
    if (open my $b, '<', "$obj/build.log") { push @made, <$b>; close $b }
    for my $l (@made) {
        if ($l =~ m{ -r -o $o/(\S+)\.o } && $l !~ / -c /) {
            my $x = $1;
            $made{$x} = [map { m{^$o/(.*)\.os?$} ? ($1) : () } grep { !/^-/ } split ' ', ($l =~ m{ -r -o \S+ (.*)$})[0]];
        } elsif ($l =~ m{^(?:\S*-)?strip\b.* -o $o/(\S+)\.o $o/(\S+)\.o\s*$}) {
            $made{$1} = [$2];
        }
    }
    my $expand;
    $expand = sub { my ($x) = @_; return ($x) unless $made{$x}; map { m{^csu/} ? () : $expand->($_) } @{ $made{$x} } };
    for my $l (@lines) {
        # make's own word for a test it could not make: its program or object
        if ($l =~ m{^make\S*: \*\*\* \[\S+: $o/\Q$area\E/($re?)(?:\.o)?\] Error}) { $broken{$1} = 1; next }
        next if $l =~ / -c /;
        next unless $l =~ m{ -o $o/\Q$area\E/($re) };
        my $t = $1;
        next if $t =~ /\./;
        $tests{$t} = 1;
        my (@o, @f, @a);
        for my $w (split ' ', $l) {
            next unless $w =~ s{^$o/}{};
            next if $w =~ m{^csu/(?:S?crt1|crti|crtn|rcrt1|grcrt1)\.o$} || $w eq "$area/$t";
            if ($w =~ /^(.*)\.o$/) { push @o, $expand->($1); push @f, $w }
            # a shared module of the test's own (tst-x-mod.so): its object,
            # x.os, linked in
            elsif ($w =~ m{^(.*/(?!lib)[^/]+)\.so$} && -e "$obj/$1.os") { push @o, $1; push @f, "$1.os" }
            # a library of glibc's as the static library a static program
            # links (libm.so.6: math/libm.a); libc's own is libc.a there,
            # libsupport the test's always
            elsif ($w =~ m{^(?:(.*)/)?lib(\w+)\.(?:so[.\d]*|a)$}) {
                my ($d, $n) = ($1 // '', $2);
                next if $n =~ /^(?:c|c_nonshared|support|support_nonshared)$/ || $w =~ m{^elf/ld};
                push @a, ($d ne '' ? "$d/" : '') . "lib$n";
            }
        }
        $objs{$t} = \@o;
        $files{$t} = \@f;
        $libs{$t} = \@a;
    }
    delete $broken{$_} for keys %tests;
    my @support = map { chomp; s/\.oS$//; "support/$_" } `ar t $obj/support/libsupport_nonshared.a`;
    $? == 0 or die "tests: no libsupport_nonshared.a in $obj/support\n";
    print "# made by tests.pl from $obj/$area.log\n";
    print "TESTS := ", join(' ', sort(keys %tests, keys %broken)), "\n";
    print "TBROKEN := ", join(' ', sort keys %broken), "\n";
    for my $t (sort keys %tests) {
        print "TOBJS_$t := ", join(' ', @{ $objs{$t} }), "\n";
        print "TFILES_$t := ", join(' ', @{ $files{$t} }), "\n";
        print "TLIBS_$t := ", join(' ', @{ $libs{$t} }), "\n";
    }
    print "SUPPORT := ", join(' ', @support), "\n";
    exit 0;
}

if ($cmd eq 'why') {
    my ($f) = @ARGV;
    open my $h, '<', $f or do { print "no log\n"; exit 0 };
    my @l = grep { /\S/ && !/^make(?:\[\d+\])?: (?:\*\*\*|Entering|Leaving)/ && !/^slot\.sh: / } map { s/\s+$//r } <$h>;
    # a tool's own message first (c2ff:, ttpc:), then an error's (the
    # linker's; not a command's, whose file names may say error), else the
    # last line
    my ($why) = reverse grep { /^(?:c2ff|s2ff|ffsplit|fftext|mki|ttpc): / } @l;
    ($why) = reverse grep { !/^(?:sh|perl|qemu-\S+|\S*gcc) / && /error|undefined reference|cannot|timeout|Killed/i } @l unless defined $why;
    $why //= $l[-1] // 'no output';
    $why =~ s/^\s+//;
    $why = substr($why, 0, 200) . ' ...' if length $why > 200;
    print "$why\n";
    exit 0;
}

sub slurp { my ($f) = @_; open my $h, '<:raw', $f or return ''; local $/; my $c = <$h>; defined $c ? $c : '' }
# (and one printed without 0x, %016lx's 16 digits of a 48-bit address: aarch64's tst-sme-* print tpidr2 so)
sub unaddr { my ($s) = @_; $s =~ s/\b0x[0-9a-f]{6,}\b/0x.../gr =~ s/\b0000[1-9a-f][0-9a-f]{11}\b/0x.../gr }
# (in a line where one side printed an address, a 5-digit one of the other's
# too: gcc's static program has its data low, tst-makecontext2's 0xe0018)
sub unaddr5 { my ($s) = @_; $s =~ s/\b0x[0-9a-f]{5}\b/0x.../gr }
# (and on riscv64 and arm a 5-digit one on both sides: gcc's static program's
# code and ttpc's both below 0x100000, tst-sigcontext-get_pc's backtrace,
# debug's tst-backtrace2 to 6 on arm)
my $low5 = 0;
sub has5 { $_[0] =~ /\b0x[0-9a-f]{5}\b/ }
# (and the program's own name, its argv[0], test.ref or test-prog, as test)
sub norm { my ($s, $t) = @_; unaddr($s) =~ s/\Q$t\E(?:\.ref|-prog)\b/$t/gr }
# (and a temporary file's name, mkstemp's or tmpnam's: a path's part whose
# last 6 letters or digits are the random ones of its XXXXXX, as any other;
# before a colon too: tst-freopen64-4's warning)
sub tmpname { my ($s) = @_; $s =~ s{(/[^/\s"']*?)[A-Za-z0-9]{6}(?=[/\s"'):]|\z)}{$1XXXXXX}gr }
# (and in string and wcsmbs the header line of the implementations,
# printf ("%20s", "") and then "\t%s" of each name, test-string.h's IMPL
# entries in the section impls, whose order is the compiler's: gcc lays a
# unit's out last first, ttpc in the source's order; that line exactly, its
# names compared as a set, every other line as it is)
my $implarea = 0;
sub implhead { my ($a, $b) = @_; my $h = qr/^ +(?:\t[A-Za-z_]\w*)+$/; $implarea && $a =~ $h && $b =~ $h && join(' ', sort split /\t/, $a) eq join(' ', sort split /\t/, $b) }
sub same {
    my ($a, $b, $t) = @_;
    ($a, $b) = (norm($a, $t), norm($b, $t));
    return 1 if $a eq $b;
    my @a = split /\n/, $a, -1;
    my @b = split /\n/, $b, -1;
    return 0 unless @a == @b;
    for my $i (0 .. $#a) {
        next if $a[$i] eq $b[$i] || tmpname($a[$i]) eq tmpname($b[$i]) || implhead($a[$i], $b[$i]);
        return 0 unless ("$a[$i]$b[$i]" =~ /0x\.\.\./ || $low5 && has5($a[$i]) && has5($b[$i])) && unaddr5($a[$i]) eq unaddr5($b[$i]);
    }
    1;
}
sub status_word { my ($s) = @_; $s == 0 ? 'PASS' : $s == 77 ? 'UNSUPPORTED' : $s >= 128 ? 'FAIL, signal ' . ($s - 128) : 'FAIL' }

if ($cmd eq 'locales') {
    my ($mk) = @ARGV;
    open my $h, '<', $mk or die "tests: cannot open $mk: $!\n";
    my $c = do { local $/; <$h> };
    $c =~ s/\\\n/ /g;
    # (LOCALES := a b \ c ... # LOCALES: the comment ends it)
    my ($l) = $c =~ /^LOCALES\s*:?=([^\n]*)/m;
    defined $l or exit 0;
    $l =~ s/#.*//;
    # (a make variable in the list, iconvdata's $(NULL) at its end: empty)
    $l =~ s/\$\([^)]*\)//g;
    print "$_\n" for split ' ', $l;
    exit 0;
}

if ($cmd eq 'run') {
    my ($dir, $t, $input) = splice @ARGV, 0, 3;
    $implarea = $dir =~ m{/(?:string|wcsmbs)/*$};
    my %env;
    $env{$1} = $2 while @ARGV && $ARGV[0] =~ /^([A-Z_][A-Z0-9_]*)=(.*)$/s && shift @ARGV;
    my @slot;
    push @slot, shift @ARGV while @ARGV && $ARGV[0] ne '--';
    shift @ARGV;
    my ($qemu, @cpus) = @ARGV;
    # (the test's arguments after a second --: make check's script's)
    my @args;
    for my $i (0 .. $#cpus) { if ($cpus[$i] eq '--') { @args = @cpus[$i + 1 .. $#cpus]; splice @cpus, $i; last } }
    $low5 = $qemu eq 'qemu-riscv64' || $qemu eq 'qemu-arm';
    # (the slot command by its full path: each run is in a folder of its own)
    @slot = map { -e $_ ? Cwd::abs_path($_) : $_ } @slot;
    my $run = "$dir/$t.run";
    my %got;
    for my $b ("ref", "prog") {
        my $bin = Cwd::abs_path($b eq 'ref' ? "$dir/$t.ref" : "$dir/$t-prog");
        for my $cpu (@cpus) {
            (my $c = $cpu) =~ s/[^\w]+/_/g;
            my $out = "$dir/$t.$b.$c";
            system('rm', '-rf', $run);
            mkdir $run or die "tests: cannot make $run: $!\n";
            # (in a folder of its own, its temporary files there too; the
            # driver's timeouts scaled for qemu)
            my $pid = fork // die "tests: cannot fork: $!\n";
            if (!$pid) {
                chdir $run or die;
                open STDIN, '<', $input or die "tests: cannot open $input: $!\n";
                open STDOUT, '>', "$out.out" or die;
                open STDERR, '>', "$out.err" or die;
                $ENV{$_} = $env{$_} for keys %env;
                $ENV{TMPDIR} = Cwd::abs_path('.');
                $ENV{TIMEOUTFACTOR} = 10;
                # (natively where the machine is the target: no qemu, one run each)
                exec @slot, ($qemu eq "native" ? ($bin) : ($qemu, "-cpu", $cpu, $bin)), @args or die "tests: cannot run $qemu: $!\n";
            }
            waitpid $pid, 0;
            my $s = $? & 127 ? 128 + ($? & 127) : $? >> 8;
            # (slot.sh's own lines, where it waited for a slot, are no stderr of the test's)
            $got{$b}{$cpu} = [$s, slurp("$out.out"), slurp("$out.err") =~ s/^slot\.sh: .*\n//mgr];
        }
    }
    system('rm', '-rf', $run);
    # (each CPU's run against gcc's on that CPU: a test that lists glibc's
    # ifunc variants, tst-memmove-overflow's "testing __memmove_sve", prints
    # other lines on another CPU, with gcc's too)
    my @diff;
    for my $cpu (@cpus) {
        my ($g, $want) = ($got{prog}{$cpu}, $got{ref}{$cpu});
        my $who = "ttpc's on $cpu";
        if ($g->[0] != $want->[0]) { push @diff, "$who: exit $g->[0], gcc's $want->[0]" }
        elsif (!same($g->[1], $want->[1], $t)) { push @diff, "$who: other output" }
        elsif (!same($g->[2], $want->[2], $t)) { push @diff, "$who: other stderr" }
    }
    my $s = $got{ref}{ $cpus[0] }[0];
    if (@diff) { print "differ: ", join('; ', @diff), "\n" }
    else { print "equal: exit $s (", status_word($s), ")", @cpus > 1 ? ", on " . join(' and ', @cpus) : '', "\n" }
    exit 0;
}

if ($cmd eq 'table') {
    my ($area, $target, $dir, @tests) = @ARGV;
    my (%n, @lines);
    my $w = 0;
    $w < length and $w = length for @tests;
    for my $t (@tests) {
        my $r = slurp("$dir/$t.result");
        chomp $r;
        $r = 'not yet: no result' if $r eq '';
        my ($kind) = $r =~ /^(equal|differ)/;
        $n{ $kind // 'not yet' }++;
        push @lines, sprintf("  %-*s  %s\n", $w, $t, $r);
    }
    printf "tests-ref %s (%s): %d tests, %d equal, %d differ, %d not yet\n", $area, $target, scalar @tests,
        $n{equal} // 0, $n{differ} // 0, $n{'not yet'} // 0;
    print @lines;
    exit 0;
}

die "usage: tests.pl mk|why|locales|run|table ...\n";
