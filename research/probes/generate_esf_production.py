"""Research-only interposition libraries: C' candidate and baseline counters."""
from pathlib import Path
import runpy
runpy.run_path("research/probes/generate_esf_codegen.py")
p=Path("test/mbio/mb_esf_condfree.c")
p.write_text(p.read_text().replace("int mb_esf_apply_condfree(","int mb_esf_apply(",1))
s=Path("src/mbio/mb_esf.c").read_text()
start=s.index("int mb_esf_apply(")
end=s.index("/*--------------------------------------------------------------------*/",start)
fn=s[start:end]
head=s[:start].split("void mb_mergesort_setup")[0]
stats="""
static unsigned long long calls, matched, dense, events, dense_events;
static unsigned long long candidate_checks, dense_checks;
static unsigned long long bins[7];
static unsigned long long max_events;
__attribute__((destructor)) static void report_esf_density(void) {
  fprintf(stderr, "ESF_DENSITY calls=%llu matched=%llu dense=%llu events=%llu dense_events=%llu checks=%llu dense_checks=%llu max=%llu bins=%llu,%llu,%llu,%llu,%llu,%llu,%llu\\n",
    calls, matched, dense, events, dense_events, candidate_checks, dense_checks, max_events,
    bins[0], bins[1], bins[2], bins[3], bins[4], bins[5], bins[6]);
}
"""
fn=fn.replace("\tint firstedit, lastedit;","\t++calls;\n\tint firstedit, lastedit;",1)
needle="\t/* apply edits */\n"
assert fn.count(needle)==1
fn=fn.replace(needle,"""
  if (lastedit >= firstedit) {
    unsigned long long n = (unsigned long long)(lastedit-firstedit+1);
    ++matched; events += n; candidate_checks += n*(unsigned long long)nbath;
    if(n>max_events)max_events=n;
    if(n>=8){++dense; dense_events+=n; dense_checks+=n*(unsigned long long)nbath;}
    ++bins[n==1?1:n<4?2:n<8?3:n<16?4:n<64?5:6];
  } else ++bins[0];
"""+needle)
Path("test/mbio/mb_esf_density.c").write_text(head+stats+fn)
