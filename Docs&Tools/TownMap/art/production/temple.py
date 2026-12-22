"""Render the approved Temple v0.2 at production quality; staging only."""
import sys,runpy
from pathlib import Path
out=Path(sys.argv[sys.argv.index("--")+1]).resolve()
full=out/"full"
full.mkdir(parents=True,exist_ok=True)
sys.argv=["blender","--",str(full),"64"]
runpy.run_path(str(Path(__file__).resolve().parents[1]/"pilots/temple_v02.py"))
