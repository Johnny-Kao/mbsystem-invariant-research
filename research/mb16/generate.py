"""Generate research-only variants from the pinned upstream source.

The unchanged clone controls for compilation/layout effects. The candidate
duplicates the source-derived replay loop only in this experiment to isolate
the dense traversal from the sparse traversal; it is not a proposed patch.
"""
from pathlib import Path

src=Path("src/mbio/mb_esf.c").read_text()
start=src.index("int mb_esf_apply(")
end=src.index("/*--------------------------------------------------------------------*/",start)
fn=src[start:end]
headers=src[:start].split("void mb_mergesort_setup")[0]
out=Path("test/mbio")
(out/"mb_esf_research_clone.c").write_text(headers+fn.replace("int mb_esf_apply(","int mb_esf_apply_clone(",1))

begin="\t\t/* loop over all beams */"
finish="\n\t\t/* reset startnextsearch */"
assert fn.count(begin)==fn.count(finish)==1
sparse=fn[fn.index(begin):fn.index(finish)].rstrip()
old="\t\t\tfor (j = firstedit; j <= lastedit; j++) {"
assert sparse.count(old)==1
dense=sparse.replace(old,"\t\t\tfor (j = index[i]; j >= firstedit && j <= lastedit; j = next[j-firstedit]) {")
# Keep the original edit order for each beam and original beam processing order.
# Allocate only on the dense path; allocation failure uses the original loop.
setup="""\t\tint *index = NULL;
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
"""
def indent(block):
    return "\n".join("\t"+line if line else "" for line in block.splitlines())
body=setup+"\t\tif (index == NULL) {\n"+indent(sparse)+"\n\t\t} else {\n"+indent(dense)+"\n\t\t}\n\n\t\tif (index != NULL) free(index);\n"
candidate=fn[:fn.index(begin)]+body+fn[fn.index(finish):]
candidate=candidate.replace("int mb_esf_apply(","int mb_esf_apply_candidate(",1)
(out/"mb_esf_research_candidate.c").write_text(headers+candidate)
