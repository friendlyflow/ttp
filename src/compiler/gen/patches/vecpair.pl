# vecpair.pl: an operator of vectors whose elements are pairs (i64, u64 on arm: two words, V r0:r1, L r12:lr; pairs.pl)
# kept only one word of a pair in vgen (F-37, found by vi2, cvecitem, uns and unr on arm):
# - the left element went on the stack with push and came back with popt0, so binop's left pair had the high word lr
#   held (v2 { 4, 5 } + { 6, 7 } gave 10 with the high word 0x1f3060, g2's address left in lr);
# - a scalar pair beside a vector (v ^ 0x8000000000000000ull, as csema writes -v of doubles; s - v) sat in a one-word
#   slot and was read back for each element with fpword, the high word the last element's; on the left it also lost its
#   high word in cc_swap, which goes through lr;
# - a compare's -1 or 0 was stored as a pair, its high word what r1 held.
# Now pushv and popv push and pop a pair where the type is one (ispair) and one word otherwise, as binop does for
# scalars; a scalar pair has a pair's slot and is loaded as one for each element, a left one changes places with V by
# cc_swap_p (both words); a compare's value of pair elements is widened to the pair (fcvt). ispair is 0 on the other
# targets: their bytes stay. Test: progs/cvecpair (exit 42, + - * & | ^ << >> compares, scalars on both sides).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;
sub blk { my ($a, $b) = split /(?=^GP\w+:$)/m, $_[0], 2; asm(10, $a) . (defined $b ? asm(8, $b) : '') }
edit(\$t, 'vgen',
  "        G1:\n          call\n            push\n          la\n            ccs\n            t0\n          ld\n            CC_depth\n            t0\n            t1\n          sd\n            0\n            t1\n            sp\n          la\n            str_vswap\n            a0\n          call\n            seq\n          call\n            push\n" =>
    asm(8, "G1:\nld 8 sp t0\nli 2 t1\nli TY_LONG a0\nbne rel:GP1 t1 t0\nld 24 sp a0\nGP1:\ncall pushv\nla ccs t0\nld CC_depth t0 t1\nsd 0 t1 sp\n" .
      "ld 8 sp t0\nli 1 t1\nbne rel:GP4 t1 t0\nld 16 sp a0\ncall ispair\nbeqz GP4 a0\nla fxn_swapp a0\ncall seq\nld 16 sp a0\ncall pushv\nj GP5\n" .
      "GP4:\nla str_vswap a0\ncall seq\ncall push\nGP5:\n"),
  "          mv\n            s11\n            a0\n          call\n            fpword\n" =>
    blk("mv s11 a0\nneg a0 a0\ncall alpush\nld 8 sp t0\nli 1 t1\nbne rel:GP7 t1 t0\nld 16 sp a0\ncall ispair\nbeqz GP7 a0\nld 16 sp a0\nj GP8\nGP7:\nli TY_LONG a0\nGP8:\ncall load\n"),
  "        G2:\n          call\n            push\n          ld\n            0\n            sp\n            a0\n          call\n            fpword\n" =>
    asm(8, "G2:\nmv s6 a0\ncall pushv\nld 0 sp a0\nneg a0 a0\ncall alpush\nld 8 sp t0\nli 2 t1\nbne rel:GP2 t1 t0\nld 24 sp a0\ncall ispair\nbeqz GP2 a0\nld 24 sp a0\nj GP3\n" .
    "GP2:\nli TY_LONG a0\nGP3:\ncall load\n"),
  "        G3:\n          call\n            popt0\n" => "        G3:\n          mv\n            s6\n            a0\n          call\n            popv\n",
  "          la\n            cc_neg\n            a0\n          call\n            seq\n        G4:\n" =>
    "          la\n            cc_neg\n            a0\n          call\n            seq\n" . asm(10, "mv s6 a0\ncall ispair\nbeqz G4 a0\nli TY_INT a0\nmv s6 a1\ncall fcvt\n") . "        G4:\n",
  "        GD:\n          call\n            popt0\n          call\n            popt0\n" =>
    asm(8, "GD:\nld 8 sp t0\nli 1 t1\nli TY_LONG a0\nbne rel:GP9 t1 t0\nld 16 sp a0\nGP9:\ncall popv\nld 8 sp t0\nli 2 t1\nli TY_LONG a0\nbne rel:GPA t1 t0\nld 24 sp a0\nGPA:\ncall popv\n"));
# x86_64's == and != of vectors (vbin: SSE2's pcmpeq b/w/d) had no form for 8-byte elements and stopped ("cannot
# compile"): they go element by element (vgen), as the other targets' do.
edit(\$t, 'vbin',
  "          j\n            VX\n        VN:\n" => "          j\n            VQ8\n        VN:\n",
  "          j\n            VX\n        VG:\n" => "          j\n            VQ8\n" . asm(8, "VQ8:\nmv s4 a0\nmv s5 a1\nmv s5 a2\nmv s5 a3\ncall vgen\nleave3\n") . "        VG:\n");
save();
