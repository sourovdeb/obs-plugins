"""Run from a workspace containing repo/ and bench/.
Place the baseline CLI at bench/baseline-0.5.1.
Extract GainForward-Examples.zip under bench/lav/.
"""
from pathlib import Path
import subprocess,json,hashlib
from concurrent.futures import ThreadPoolExecutor
root=Path("bench/lav/GainForward Examples")
outdir=Path("bench/lav-results");outdir.mkdir(exist_ok=True)
def run(src):
    name=src.stem.replace(" ","-")
    inp=outdir/(name+".wav")
    subprocess.run(["ffmpeg","-v","error","-y","-i",str(src),"-ar","48000","-ac","1","-c:a","pcm_f32le",str(inp)],check=True)
    results={}
    for version,exe in [("0.5.1","bench/baseline-0.5.1"),("0.6.0","repo/obs_plugins/build/voice-match")]:
        dest=outdir/(name+"-"+version+".wav"); report=dest.with_suffix(".json")
        p=subprocess.run([exe,"render","--input",str(inp),"--output",str(dest),"--report",str(report)],capture_output=True,text=True)
        results[version]={"exit":p.returncode,"report":json.loads(report.read_text())}
    return {"source":str(src),"sha256":hashlib.sha256(src.read_bytes()).hexdigest(),"results":results}
sources = sorted(root.glob("*.wav"))
if len(sources) != 4:
    raise SystemExit(f"Expected four lav recordings under {root}, found {len(sources)}")
with ThreadPoolExecutor(2) as ex:
    rows = list(ex.map(run, sources))
(outdir/"comparison.json").write_text(json.dumps(rows,indent=2))
for row in rows:
 print(Path(row["source"]).name,[(k,v["report"]["ffmpegLufs"],v["report"]["ffmpegTruePeakDbtp"],v["report"]["feasible"]) for k,v in row["results"].items()],flush=True)
