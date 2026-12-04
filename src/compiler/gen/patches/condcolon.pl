# condcolon.pl: an empty text before a ternary's : is the text (fault 48,
# progs4's OpenSSL: char *pathsep = ossl_ends_with_dirsep (ctx->uri) ? "" :
# "/", which csema writes pathsep: char * pointer cond ? cast char * pointer
# \e : ..., stopped "several items need array: pathsep"; as an assignment
# "wrong number of arguments: ="). items and item1 count a list's items and
# pass over a ternary's parts: past a ? they look for its : with iscolon,
# which since emptypart.pl takes an empty leaf for an empty : as well (an
# empty part where ttpc asks for one). The "" of the then part was taken for
# the :, the real : after it then began a new item. A ternary's : is only the
# word itself, so now items and item1 ask colon1: a leaf whose text is
# exactly ":". An empty text after cast char * pointer as a call's
# argument, after =, as a local's item and in a local's list was already the
# text "" (and stays it, in a ternary too). Test: progs/ccondtext.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

for my $f (qw(cc/items cc/item1)) {
    my ($from, $to) = find(\$t, $f);
    my $b = substr($t, $from, $to - $from);
    my $n = ($b =~ s/^( +)call\n\1  iscolon\n/$1call\n$1  colon1\n/mg);
    die "condcolon: $f: iscolon $n times, not 1\n" unless $n == 1;
    substr($t, $from, $to - $from) = $b;
}
{
    my ($from, $to) = find(\$t, 'cc/iscolon');
    substr($t, $to, 0) = fn('colon1', "
    # 1 where the leaf a0 is the word : itself (a ternary's), not an empty leaf
    lbu NODE_content_len a0 t0
    li 1 t1
    bne rel:K1 t1 t0
    lbu NODE_children_len a0 t0
    bnez K1 t0
    ld NODE_content a0 t0
    lbu 0 t0 t0
    li 58 t1
    bne rel:K1 t1 t0
    li 1 a0
    ret
K1:
    li 0 a0
    ret
", 6);
}
save();
