"""Research only: construct C from the unmodified loop and T2 dense loop.
The generated duplicate loop is intentional for this compiler-isolation test,
not a proposal to duplicate the production edit rules.
"""
from pathlib import Path
import runpy
runpy.run_path("research/probes/generate_esf_index.py")
s=Path("src/mbio/mb_esf.c").read_text()
start=s.index("int mb_esf_apply(")
end=s.index("/*--------------------------------------------------------------------*/",start)
base=s[start:end]
b=Path("test/mbio/mb_esf_indexed.c").read_text()
b=b[b.index("int mb_esf_apply_indexed("):]
loopstart="\t\t/* loop over all beams */"
loopend="\n\t\t/* reset startnextsearch */"
assert base.count(loopstart)==base.count(loopend)==1
sparse=base[base.index(loopstart):base.index(loopend)].rstrip()
dense=b[b.index(loopstart):b.index("\t\tfree(index);")].rstrip()
assert "index ?" not in sparse
# No per-edit choice in either path. Both derive from the same original body.
dense=dense.replace("j = index ? index[i] : firstedit; j >= firstedit && j <= lastedit; j = index ? next[j-firstedit] : j+1",
                    "j = index[i]; j >= firstedit && j <= lastedit; j = next[j-firstedit]")
assert "index ?" not in dense
prefix=b[:b.index(loopstart)]
tail=b[b.index("\t\tfree(index);"):]
def indent(block):
    return "\n".join("\t"+line if line else "" for line in block.splitlines())
c=prefix+"\t\tif (index == NULL) {\n"+indent(sparse)+"\n\t\t} else {\n"+indent(dense)+"\n\t\t}\n\n"+tail
c=c.replace("int mb_esf_apply_indexed(","int mb_esf_apply_hybrid(",1)
Path("test/mbio/mb_esf_hybrid.c").write_text(s[:start].split("void mb_mergesort_setup")[0]+c)
