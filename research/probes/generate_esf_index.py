from pathlib import Path
s=Path("src/mbio/mb_esf.c").read_text()
start=s.index("int mb_esf_apply(")
end=s.index("/*--------------------------------------------------------------------*/",start)
fn=s[start:end].replace("int mb_esf_apply(","int mb_esf_apply_indexed(",1)
old="\t\tbool apply;\n"
new="""\t\t/* Research prototype: build stable per-beam lists over the existing edit range. */
\t\tint *index = NULL;
\t\tint *next = NULL;
\t\tif (nbath > 0 && lastedit - firstedit + 1 >= 8) {
\t\t\tindex = malloc(((size_t)nbath + (size_t)(lastedit - firstedit + 1)) * sizeof(int));
\t\t\tif (index != NULL) {
\t\t\t\tnext = index + nbath;
\t\t\t\tfor (int i = 0; i < nbath; i++) index[i] = -1;
\t\t\t\tfor (int k = lastedit; k >= firstedit; k--) {
\t\t\t\t\tint b = esf->edit[k].beam - beamoffset;
\t\t\t\t\tif (b >= 0 && b < nbath) {
\t\t\t\t\t\tnext[k - firstedit] = index[b];
\t\t\t\t\t\tindex[b] = k;
\t\t\t\t\t}
\t\t\t\t}
\t\t\t}
\t\t}
\t\tbool apply;
"""
assert fn.count(old)==1
fn=fn.replace(old,new)
old="\t\t\tfor (j = firstedit; j <= lastedit; j++) {"
new="\t\t\tfor (j = index ? index[i] : firstedit; j >= firstedit && j <= lastedit; j = index ? next[j-firstedit] : j+1) {"
assert fn.count(old)==1
fn=fn.replace(old,new)
old="\t\t/* reset startnextsearch */"
assert fn.count(old)==1
fn=fn.replace(old,"\t\tfree(index);\n"+old)
Path("test/mbio/mb_esf_indexed.c").write_text(s[:start].split("void mb_mergesort_setup")[0]+fn)
