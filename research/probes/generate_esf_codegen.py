"""Compiler-isolation experiment; no production edits."""
from pathlib import Path
import runpy
runpy.run_path("research/probes/generate_esf_hybrid.py")
src=Path("src/mbio/mb_esf.c").read_text()
start=src.index("int mb_esf_apply(")
end=src.index("/*--------------------------------------------------------------------*/",start)
headers=src[:start].split("void mb_mergesort_setup")[0]
Path("test/mbio/mb_esf_clone.c").write_text(headers+src[start:end].replace("int mb_esf_apply(","int mb_esf_apply_clone(",1))
c=Path("test/mbio/mb_esf_hybrid.c").read_text()
assert c.count("free(index);")==1
Path("test/mbio/mb_esf_condfree.c").write_text(c.replace("int mb_esf_apply_hybrid(","int mb_esf_apply_condfree(",1).replace("free(index);","if (index != NULL) free(index);"))
bench=Path("research/probes/esf_density_abc.cc").read_text()
bench=bench.replace("{128,512,1024}","{512,1024}").replace("{0,1,2,4,7,8,16,64,256}","{0,1,2,4,7,8,64}")
decl='extern "C" int mb_esf_apply_clone(int, struct mb_esf_struct *, double, int, int, char *, int *);\nextern "C" int mb_esf_apply_condfree(int, struct mb_esf_struct *, double, int, int, char *, int *);\n'
bench=decl+bench # declarations need struct forward (C++ elaborated type), fine
for name, funcs in [("layout","mb_esf_apply,mb_esf_apply_clone,mb_esf_apply_hybrid"),("free","mb_esf_apply_clone,mb_esf_apply_hybrid,mb_esf_apply_condfree")]:
    Path("test/mbio/codegen_"+name+".cc").write_text(bench.replace("mb_esf_apply,mb_esf_apply_indexed,mb_esf_apply_hybrid",funcs))
