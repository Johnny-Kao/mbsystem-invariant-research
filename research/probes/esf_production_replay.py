"""Actual survey replay: distinguish published edits from reconstructed flags."""
from pathlib import Path
import os, shutil, subprocess, time, statistics, json, hashlib, zipfile, urllib.request
root=Path.cwd()
work=root/"evidence"/"work"; work.mkdir(parents=True,exist_ok=True)
evidence=work.parent
candidate=root/"build/test/mbio/libesf_production_candidate.so"
density=root/"build/test/mbio/libesf_production_density.so"
assert candidate.exists() and density.exists()
def call(args,log=None,env=None,out=None):
    if log is None: log=evidence/"operations.log"
    with log.open("ab") as f:
        if out is None: return subprocess.run(args,stdout=f,stderr=subprocess.STDOUT,env=env,check=True)
        with out.open("wb") as o:return subprocess.run(args,stdout=o,stderr=f,env=env,check=True)
def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()
cases=[]
# Predetermined published lines; archives may not be publicly downloadable at run time.
prefix="https://download.pangaea.de/dataset/957033/files/"
for stem in ["0000_20160420_191207_Meteor_EM122","0001_20160420_194213_Meteor_EM122","0002_20160420_201209_Meteor_EM122"]:
    try:
        d=work/stem;d.mkdir(exist_ok=True)
        source=d/"survey.mb59"
        for filename,dest in [(stem+".mb59",source),(stem+".zip",d/"raw.zip"),(stem+"p.zip",d/"processed.zip")]:
            with urllib.request.urlopen(prefix+filename,timeout=25) as res,dest.open("wb") as f:
                shutil.copyfileobj(res,f)
        for archive in (d/"raw.zip",d/"processed.zip"):
            with zipfile.ZipFile(archive) as z:
                names=[n for n in z.namelist() if n.lower().endswith((".esf",".mbesf"))]
                print("ARCHIVE",archive.name,"ESF",names,flush=True)
                # Match exact original converted filename or its processed-stage name.
                matches=[n for n in names if Path(n).name in (stem+".mb59.esf",stem+".mb59.mbesf")]
                if len(matches)==1:
                    dst=d/"survey.mb59.esf"; dst.write_bytes(z.read(matches[0]))
                    cases.append((stem,source,dst,59,"published_original_edit",True));break
        else:
            print("NO_ORIGINAL_ESF",stem,flush=True)
    except Exception as e:
        print("EXTERNAL_BLOCKER",stem,repr(e),flush=True)
# Repository fixtures: actual flags extracted by official mbgetesf, not historical ESF files.
fixtures=[
 ("nbp1403_filtered_em120",root/"test/utilities/testdata/mb56/nbp1403-filtered-em120.mb56",56),
 ("meteor_em122",root/"test/utilities/testdata/mb58/0008_20111219_210356_METEOR_EM122.snipped.all",58),
 ("tahoe_em1000",root/"test/utilities/testdata/mb51/tahoe_98_134.0.em1000.mb51",51)]
for name,src,fmt in fixtures:
    d=work/name;d.mkdir(exist_ok=True)
    target=d/f"survey.mb{59 if fmt==58 else fmt}"
    try:
        if fmt==58:call(["mbcopy","-F58/59","-I"+str(src),"-O"+str(target)])
        else:shutil.copy2(src,target)
        outfmt=59 if fmt==58 else fmt
        esf=Path(str(target)+".esf")
        call(["mbgetesf","-F"+str(outfmt),"-I"+str(target),"-M1","-O"+str(esf),"-V"])
        cases.append((name,target,esf,outfmt,"reconstructed_existing_flags",False))
    except Exception as e:print("FIXTURE_BLOCKER",name,repr(e),flush=True)
valid=0
for name,src,esf,fmt,kind,published in cases:
    d=src.parent
    print("CASE",name,kind,"bytes",src.stat().st_size,"esf_bytes",esf.stat().st_size,
          "sha256",sha(src),sha(esf),flush=True)
    try:
        call(["mbset","-F"+str(fmt),"-I"+str(src),"-PEDITSAVEMODE:1","-PEDITSAVEFILE:"+str(esf)])
        def process(tag,lib=None):
            dest=d/f"{tag}.mb{fmt}"
            log=evidence/f"{name}-{tag}.log"
            env=os.environ.copy()
            if lib:env["LD_PRELOAD"]=str(lib)
            else:env.pop("LD_PRELOAD",None)
            t=time.perf_counter()
            call(["mbprocess","-F"+str(fmt),"-I"+str(src),"-O"+str(dest),"-P","-V"],log=log,env=env)
            return time.perf_counter()-t,dest,log
        _,_,log=process("profile",density)
        profile=[l for l in log.read_text(errors="replace").splitlines() if l.startswith("ESF_DENSITY")]
        print("PROFILE",name,*profile,flush=True)
        if not profile:raise RuntimeError("interposition not observed")
        if all("calls=0 " in l for l in profile):print("NO_ESF_CALLS",name,flush=True);continue
        times={"A":[],"C":[]}
        paths={}
        for order in (("A","C"),("C","A"),("A","C"),("C","A")):
            for tag in order:
                t,p,_=process(tag,candidate if tag=="C" else None)
                times[tag].append(t);paths[tag]=p
        for tag in ("A","C"):
            call(["mblist","-F"+str(fmt),"-I"+str(paths[tag]),"-MA","-OM#FDz","-Q"],out=evidence/f"{name}-{tag}.tsv")
        a=evidence/f"{name}-A.tsv";c=evidence/f"{name}-C.tsv"
        if a.stat().st_size==0 or a.read_bytes()!=c.read_bytes():
            raise RuntimeError("empty or unequal extracted output")
        print("E2E",name,kind,"A_sec",statistics.median(times["A"]),"C_sec",statistics.median(times["C"]),
              "speedup",statistics.median(times["A"])/statistics.median(times["C"]),
              "parity=PASS","rows",len(a.read_bytes().splitlines()),flush=True)
        valid+=1
    except Exception as e:
        print("CASE_BLOCKER",name,repr(e),flush=True)
        # An output mismatch is a failure, not a missing dataset.
        if "unequal" in str(e):raise
print("SUMMARY",json.dumps({"usable_replay_cases":valid,"total_cases":len(cases),
     "published_cases":sum(c[-1] for c in cases)}),flush=True)
if valid==0:raise SystemExit("No valid replay evidence")
