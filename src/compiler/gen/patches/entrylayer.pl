# entrylayer.pl: an asm entry whose code begins in a layer is found from
# asm too (fault 50, tests4's svmlsse4.c on x86_64: "unknown name:
# __svml_stanh_data_internal_avx2"). libmvec's _ZGVbN4v_tanhf_sse4 reads
# its table at __svml_stanh_data_internal_avx2, a data label of
# _ZGVdN8v_tanhf_avx2 that s2ff writes as an entry (asm first) of more
# words than a node holds: the label's first child is a layer, 0:, and the
# asm is that layer's first. entryfind (asmentry.pl: eval_arg's last look,
# among the placed labels) took only a label whose own first child is asm.
# Now it looks through the layers that begin the label (lhead) for it, as
# C's way to an entry (entin) and the assembler's layers do. Test: ALLPROG
# svmlentry (tanhf's sse4 and avx2 both reached, x86_64).
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

edit(\$t, 'entryfind', asm(6, "
    ld NODE_children s7 t0
    ld 0 t0 t0
    ld NODE_content t0 a0
") => asm(6, "
    mv s7 a0
    call lhead
    lbu NODE_children_len a0 t0
    beqz EF7 t0
    ld NODE_children a0 t0
    ld 0 t0 t0
    ld NODE_content t0 a0
"));
save();
