"""Metamorphic oracle from the documented separate port/starboard bias contract.
Real upstream EM122 survey excerpt; controlled constant SVP and +/-0.5 deg settings.
Not a claim about errors in the original survey's historical processing.
"""
from pathlib import Path
import math

def rows(case):
    out = {}
    for line in Path(f"evidence/{case}.tsv").read_text().splitlines():
        fields = line.split()
        if len(fields) != 5:
            continue
        try:
            t, beam, flag, x, z = map(float, fields)
        except ValueError:
            continue
        key = (t, int(beam))
        if key in out:
            raise RuntimeError(f"Duplicate beam identity {key} in {case}")
        out[key] = (int(flag), x, z)
    return out

zero, port, starboard, split = [rows(case) for case in ("zero","port","starboard","split")]
print("ROWS", len(zero),len(port),len(starboard),len(split))
if not zero or not (zero.keys() == port.keys() == starboard.keys() == split.keys()):
    raise RuntimeError("Harness failure: unmatched beam identities or empty output")
# Select unflagged, finite, well-separated beams. Require original and both
# single-bias reference outputs to agree on side, avoiding nadir ambiguity.
counts = {"port":0,"starboard":0}
mismatches = dict.fromkeys(counts,0)
maximum = dict.fromkeys(counts,0.0)
for k, (flag,x,z) in zero.items():
    refs = [port[k],starboard[k],split[k]]
    if flag != 0 or any(r[0]!=0 for r in refs):
        continue
    if not all(math.isfinite(v) for v in (x,z,*[v for r in refs for v in r[1:]])):
        continue
    if abs(x)<20 or x*port[k][1]<=0 or x*starboard[k][1]<=0:
        continue
    side = "port" if x<0 else "starboard"
    expected = port[k] if side=="port" else starboard[k]
    other = starboard[k] if side=="port" else port[k]
    if math.hypot(expected[1]-other[1],expected[2]-other[2]) < 0.1:
        continue
    error = math.hypot(split[k][1]-expected[1],split[k][2]-expected[2])
    counts[side] += 1
    mismatches[side] += error > 0.03
    maximum[side] = max(maximum[side],error)
print("ELIGIBLE",counts,"MISMATCHES",mismatches,"MAX_HORIZONTAL_VERTICAL_DELTA_M",maximum)
if min(counts.values())<10:
    raise RuntimeError("Harness failure: insufficient eligible beams on both sides")
assert sum(mismatches.values())==0, "Separate roll-bias selection violates side-specific single-bias composition"
