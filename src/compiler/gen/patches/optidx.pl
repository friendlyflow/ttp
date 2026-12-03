# optidx.pl: -O, scaled-index addressing on x86_64 (lane S3, item 4),
# after optreg.pl; run with T=macros/x86_64.ff.txt (then make refresh),
# then on ttpc.ff (in src/compiler: it reads macros/<target>.ff.txt).
#
#   a[i] and p + i were the element's size into X (cc_li_pos k cc_x), then
#   cc_mulx (V = i * k), the base into L (cc_pop, or L set before), cc_add
#   (V = L + V): on x86_64 mov, imul, pop, add, and the load after it one
#   more. With -O stage C (optc) holds, where k is 1, 2, 4 or 8, cc_li_pos k
#   cc_x (optc_s 40), cc_mulx after it (41), one cc_pop after that (optx_p),
#   cc_add after them (42: V = L + V * k + d, d 0, optx_d); then
#     a cc_load_X is cc_ldix_X k d: V = the load at L + V * k + d (x86_64
#       movq.x d r10 rax k rax, extended as cc_load_X);
#     li_pos or li_neg e into X (43), cc_addx after it (a field's offset)
#       makes d d + e, while it stays inside -2^20..2^20 (42 again);
#     anything else gets cc_leaix k d (V = L + V * k + d: leaq.x) first;
#   any other primitive after a part of it gets the part as it was first
#   (the pop with it, in its place), then goes through stage C again.
#   p->x was a field's offset into X (cc_li_pos d cc_x, d not 1 2 4 8: 44),
#   then cc_addx (V = V + d: 45, li e into X and cc_addx after it make d
#   d + e: 46), then the load: on x86_64 mov, add, mov. Stage C makes
#     a cc_load_X after it cc_lddx_X d: V = the load at V + d (movq.m d rax
#       rax, extended as cc_load_X); li k X (k 1 2 4 8: 40) and cc_addx
#       is such a field too;
#     anything else gets cc_addxd d (V = V + d: addq.i) first.
#   L is as cc_add leaves it (the base). X is not set by them (k, d and e
#   were only cc_mulx's and cc_addx's: the C layer sets X right before each
#   primitive that reads it; check-Ol's optxcheck.pl stops where one reads
#   it after them).
#
# The decisions depend only on the primitives' names and li's values (known
# in both passes) and the target (targ_abi 3): pass 1 and pass 2 make the
# same. Not inside compile time (stage C is not run there). Without -O every
# byte is as before.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

my @tx = qw(i8 i16 i32 i64 u8 u16 u32 u64);

# ---- the macros of x86_64 (the other targets have none: stage C makes them only there)
if ($tf =~ m{(?:^|/)x86_64\.ff\.txt$}) {
    my %ld = (i8 => 'movsbq.x d r10 rax k rax', i16 => 'movswq.x d r10 rax k rax', i32 => 'movslq.x d r10 rax k rax',
        i64 => 'movq.x d r10 rax k rax', u8 => 'movzbq.x d r10 rax k rax', u16 => 'movzwq.x d r10 rax k rax',
        u32 => 'movl.x d r10 rax k eax', u64 => 'movq.x d r10 rax k rax');
    my $m = fn('cc_leaix', "k\nd\nleaq.x d r10 rax k rax");
    $m .= fn("cc_ldix_$_", "k\nd\n$ld{$_}") for @tx;
    $m .= fn('cc_addxd', "d\naddq.i d rax");
    for (@tx) { (my $md = $ld{$_}) =~ s/\.x d r10 rax k /.m d rax / or die; $m .= fn("cc_lddx_$_", "d\n$md") }
    my $line = "    cc_leaix k d, cc_ldix_X k d (optidx.pl): V = L + V * k + d, k 1 2 4 8 (lea), and the load at it as cc_load_X: an element's address and the element; cc_addxd d, cc_lddx_X d: V + d (a field's address) and the load at it.\n";
    $t =~ s/^(opt:\n  comment\n(?:    .*\n)+)/$1$line/m or die "optidx: no opt: group in $tf\n";
    $t =~ s/^(opt:\n(?:  .*\n)+)/$1$m/m or die "optidx: no opt: group in $tf\n";
    save();
    exit;
}
exit if $tf =~ m{(?:^|/)(riscv64|aarch64|arm)\.ff\.txt$};

# ---- the variables and the names (one label, optx_tab, its lists at offsets: layer 2 is full)
once(\$t, "  optc_s:\n    reserve\n      8\n", "  optc_s:\n    reserve\n      8\n" . join('', map { "  $_:\n    reserve\n      8\n" } qw(optx_k optx_p optx_d optx_e)), 'optc_s');
my $s12 = join '', map { my $n = "cc_ldix_$_"; $n . ('\x00' x (12 - length $n)) } @tx;
my $d12 = join '', map { my $n = "cc_lddx_$_"; $n . ('\x00' x (12 - length $n)) } @tx;
my @xt = ([optx_x => 'cc_x\x00'], [optx_mulx => 'cc_mulx\x00'], [optx_add => 'cc_add\x00'], [optx_addx => 'cc_addx\x00'],
    [optx_lea => 'cc_leaix\x00'], [optx_ldix => $s12], [optx_lddx => $d12], [optx_addxd => 'cc_addxd\x00']);
my (%xoff, $o);
$o = 0;
for (@xt) { $xoff{$_->[0]} = $o; (my $b = $_->[1]) =~ s/\\x00/\0/g; $o += length $b }
once(\$t, "  optc_nm:\n", "  optx_tab:\n" . join('', map { "    ascii\n      $_->[1]\n" } @xt) . "  optc_nm:\n", 'optc_nm');
my $xla = sub { my $c = shift; $c =~ s/^(\s*)la (optx_(?:x|mulx|add|addx|lea|ldix|lddx|addxd)) (\S+)$/$1la optx_tab $3\n$1addi $xoff{$2} $3 $3/mg; $c };

# ---- optsync's list again, with the new macros
{
    my (%all, %kill, %body);
    for my $k (qw(riscv64 x86_64 aarch64 arm)) {
        open my $h, '<', "macros/$k.ff.txt" or die "optidx: macros/$k.ff.txt: $!\n";
        my ($g, $m, $op, $last);
        my $done = sub {
            $kill{$m}++ if defined $op && $op =~ /^(jal|jalr)$/ && ($last // '') ne 'zero';
            $op = $last = undef;
        };
        while (<$h>) {
            if (/^(\S+):$/) { $done->() if defined $m; $g = $1; $m = undef; next }
            if (/^  (\S+):$/) { $done->() if defined $m; $m = "$k $1"; $all{$1}++ if $g eq 'c' || $g eq 'opt'; next }
            next unless defined $m;
            if (/^( +)(\S+)$/) {
                my ($i, $w) = (length $1, $2);
                if ($i == 4) { $done->(); $op = $w } elsif ($i == 6) { $last = $w }
                $kill{$m}++ if $w =~ /^(sp|rsp|esp|wsp)$/
                    || ($i == 4 && $w =~ /^(push\S*|pop\S*|call\S*|leave|enter|ret|retr|bl|blr|blx|svc|ecall|syscall|stm\S*|ldm\S*)$/);
                push @{ $body{$m} }, $w;
            }
        }
        $done->() if defined $m;
    }
    for (my $more = 1; $more;) {
        $more = 0;
        for my $m (keys %body) {
            next if $kill{$m};
            my ($k) = split ' ', $m;
            if (grep { $kill{"$k $_"} } @{ $body{$m} }) { $kill{$m}++; $more = 1 }
        }
    }
    my %dead = map { (split ' ')[1] => 1 } keys %kill;
    my @keep = sort grep { !$dead{$_} } keys %all;
    die "optidx: cc_leaix not in the macros (T=macros/x86_64.ff.txt first)\n" unless grep { $_ eq 'cc_leaix' } @keep;
    sub h { my $h = 0; $h = ($h * 31 + ord) & 0xffffffff for split //, $_[0]; $h & 511 }
    my (@slot, $blob, $off) = ((0) x 512);
    $blob = "\\x00"; $off = 1;
    for my $n (@keep) {
        my $i = h($n);
        $i = ($i + 1) & 511 while $slot[$i];
        $slot[$i] = $off;
        $blob .= "$n\\x00"; $off += length($n) + 1;
    }
    die "optidx: the names are past 32 KiB\n" if $off > 32767;
    my $tab = '';
    for my $d (0 .. 127) {
        my $v = join "", map { sprintf "%04x", $slot[4 * $d + 3 - $_] } 0 .. 3;
        $tab .= "    dword\n      0x$v\n";
    }
    my @nm;
    while (length $blob > 200) { $blob =~ s/^(.{180,200}?\\x00)//s or $blob =~ s/^(.{200})//s; push @nm, $1 }
    push @nm, $blob if length $blob;
    my $nm = join '', map { "    ascii\n      $_\n" } @nm;
    $t =~ s/^  opt_spnm:\n.*?^  opt_spht:\n(?:    dword\n      0x[0-9a-f]+\n){128}/  opt_spnm:\n$nm  align\n    8\n  opt_spht:\n$tab/ms or die "optidx: optsync's table\n";
}

# ---- optc: the states 40..43 (before optimm's OTOP; its flushes come back here)
edit(\$t, 'optc', "          j\n            OTOP\n", "          j\n            OXT\n", "        OTOP:\n", asm(8, $xla->("
    OXT:
    li 40 t0
    bge rel:OX1 t0 s10
    bnez OTOP s10
    la targ_abi t0
    ld 0 t0 t0
    li 3 t1
    bne rel:OTOP t1 t0
    li 2 t0
    bne rel:OTOP t0 s5
    beqz OTOP s9
    mv s9 a0
    la optx_x a2
    call cstreq
    beqz OTOP a0
    mv s4 a0
    la opt_lipos a2
    call cstreq
    bnez OX0 a0
    mv s4 a0
    la opt_lineg a2
    call cstreq
    beqz OTOP a0
    OX0:
    la optx_e t0
    sd 0 s6 t0
    la optx_p t0
    sd 0 zero t0
    la optx_d t0
    sd 0 zero t0
    li 44 s10
    li 1 s11
    OX2:
    beq rel:OX3 s11 s6
    slli 1 s11 s11
    li 8 t0
    bge rel:OX2 s11 t0
    j OCH
    OX3:
    la optx_k t0
    sd 0 s11 t0
    li 40 s10
    j OCH
    OX1:
    li 44 t0
    bge rel:OXD t0 s10
    li 40 t0
    bne rel:OX4 t0 s10
    bnez OXF s5
    mv s4 a0
    la optx_mulx a2
    call cstreq
    beqz OXA a0
    li 41 s10
    j OCH
    OXA:
    mv s4 a0
    la optx_addx a2
    call cstreq
    beqz OXF a0
    la optx_e t0
    ld 0 t0 t1
    la optx_d t0
    sd 0 t1 t0
    li 45 s10
    j OCH
    OXD:
    li 44 t0
    bne rel:OXG t0 s10
    bnez OXF s5
    mv s4 a0
    la optx_addx a2
    call cstreq
    beqz OXF a0
    la optx_e t0
    ld 0 t0 t1
    la optx_d t0
    sd 0 t1 t0
    li 45 s10
    j OCH
    OXG:
    li 45 t0
    bne rel:OXI t0 s10
    bnez OXH s5
    mv s4 a0
    la opt_lds a1
    li 12 a2
    li 8 a3
    call orin
    bltz OXF a0
    slli 2 a0 t1
    slli 3 a0 t2
    add t1 t2 t1
    la optx_lddx s4
    add t1 s4 s4
    la optc_s t0
    sd 0 zero t0
    li 1 s5
    la optx_d t0
    ld 0 t0 s6
    li 0 s9
    j OCE
    OXH:
    li 2 t0
    bne rel:OXF t0 s5
    beqz OXF s9
    mv s9 a0
    la optx_x a2
    call cstreq
    beqz OXF a0
    mv s4 a0
    la opt_lipos a2
    call cstreq
    bnez OXH1 a0
    mv s4 a0
    la opt_lineg a2
    call cstreq
    beqz OXF a0
    OXH1:
    la optx_e t0
    sd 0 s6 t0
    li 46 s10
    j OCH
    OXI:
    bnez OXF s5
    mv s4 a0
    la optx_addx a2
    call cstreq
    beqz OXF a0
    la optx_e t0
    ld 0 t0 t1
    la optx_d t0
    ld 0 t0 t2
    add t1 t2 t2
    li 1 t3
    slli 20 t3 t3
    bge rel:OXF t3 t2
    sub t3 zero t4
    blt rel:OXF t4 t2
    sd 0 t2 t0
    li 45 s10
    j OCH
    OX4:
    li 41 t0
    bne rel:OX6 t0 s10
    bnez OXF s5
    la optx_p t0
    ld 0 t0 t1
    bnez OX5 t1
    mv s4 a0
    la opt_pop a2
    call cstreq
    beqz OX5 a0
    la optx_p t0
    li 1 t1
    sd 0 t1 t0
    j OCH
    OX5:
    mv s4 a0
    la optx_add a2
    call cstreq
    beqz OXF a0
    li 42 s10
    j OCH
    OX6:
    li 42 t0
    bne rel:OX8 t0 s10
    bnez OX7 s5
    mv s4 a0
    la opt_lds a1
    li 12 a2
    li 8 a3
    call orin
    bltz OXF a0
    slli 2 a0 t1
    slli 3 a0 t2
    add t1 t2 t1
    la optx_ldix s4
    add t1 s4 s4
    j OXE
    OX7:
    li 2 t0
    bne rel:OXF t0 s5
    beqz OXF s9
    mv s9 a0
    la optx_x a2
    call cstreq
    beqz OXF a0
    mv s4 a0
    la opt_lipos a2
    call cstreq
    bnez OX9 a0
    mv s4 a0
    la opt_lineg a2
    call cstreq
    beqz OXF a0
    OX9:
    la optx_e t0
    sd 0 s6 t0
    li 43 s10
    j OCH
    OX8:
    bnez OXF s5
    mv s4 a0
    la optx_addx a2
    call cstreq
    beqz OXF a0
    la optx_e t0
    ld 0 t0 t1
    la optx_d t0
    ld 0 t0 t2
    add t1 t2 t2
    li 1 t3
    slli 20 t3 t3
    bge rel:OXF t3 t2
    sub t3 zero t4
    blt rel:OXF t4 t2
    sd 0 t2 t0
    li 42 s10
    j OCH
    OXF:
    call optcf
    li 0 s10
    j OXT
    OXE:
    la optc_s t0
    sd 0 zero t0
    la optx_p t0
    ld 0 t0 t1
    beqz OXE1 t1
    la optc_in t0
    li 1 t1
    sd 0 t1 t0
    la opt_pop a0
    li 0 a1
    li 0 a5
    call prim0
    la optc_in t0
    sd 0 zero t0
    OXE1:
    li 2 s5
    la optx_k t0
    ld 0 t0 s6
    la optx_d t0
    ld 0 t0 s7
    li 0 s9
    j OCE
")) . "        OTOP:\n");
$t =~ s/^(      optc:\n        comment\n)/$1          40 cc_li_pos k cc_x held (k 1 2 4 8, x86_64), 41 and cc_mulx (and a cc_pop, optx_p), 42 and cc_add (+ d, optx_d), 43 and li e into X before a cc_addx: an element's address in one lea, a load after it one load (optidx.pl)\n          44 li d into X, 45 and cc_addx (V + d), 46 and li e into X: a field's load at V + d in one load, else V + d in one add (optidx.pl)\n/m or die;

# ---- optcf: the states of an element
edit(\$t, 'optcf', "        OF1:\n          sd\n            0\n            zero\n            t0\n", "        OF1:\n          sd\n            0\n            zero\n            t0\n" . asm(10, "
    li 40 t2
    bge rel:OFX t2 t1
"), "          ret\n        OFI:\n", "          ret\n" . asm(8, $xla->("
    OFX:
    enter2
    mv t1 s4
    la optc_in t0
    li 1 t1
    sd 0 t1 t0
    li 44 t0
    bge rel:OFXD t0 s4
    li 42 t0
    bge rel:OFX5 t0 s4
    la opt_lipos a0
    li 2 a1
    la optx_k t0
    ld 0 t0 a2
    li 0 a3
    la optx_x a5
    call prim0
    li 40 t0
    beq rel:OFX9 t0 s4
    la optx_mulx a0
    li 0 a1
    li 0 a5
    call prim0
    la optx_p t0
    ld 0 t0 t1
    beqz OFX9 t1
    la opt_pop a0
    li 0 a1
    li 0 a5
    call prim0
    j OFX9
    OFX5:
    la optx_p t0
    ld 0 t0 t1
    beqz OFX6 t1
    la opt_pop a0
    li 0 a1
    li 0 a5
    call prim0
    OFX6:
    la optx_lea a0
    li 2 a1
    la optx_k t0
    ld 0 t0 a2
    la optx_d t0
    ld 0 t0 a3
    li 0 a5
    call prim0
    li 43 t0
    bne rel:OFX9 t0 s4
    la opt_lipos a0
    la optx_e t0
    ld 0 t0 a2
    bgez OFX7 a2
    la opt_lineg a0
    OFX7:
    li 2 a1
    li 0 a3
    la optx_x a5
    call prim0
    j OFX9
    OFXD:
    li 44 t0
    beq rel:OFXL t0 s4
    la optx_addxd a0
    li 1 a1
    la optx_d t0
    ld 0 t0 a2
    li 0 a5
    call prim0
    li 46 t0
    bne rel:OFX9 t0 s4
    OFXL:
    la opt_lipos a0
    la optx_e t0
    ld 0 t0 a2
    bgez OFXL1 a2
    la opt_lineg a0
    OFXL1:
    li 2 a1
    li 0 a3
    la optx_x a5
    call prim0
    OFX9:
    la optc_in t0
    sd 0 zero t0
    leave2
")) . "        OFI:\n");
save();
