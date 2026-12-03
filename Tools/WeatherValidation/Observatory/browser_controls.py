"""Drive an instrumented copy of the actual observatory page in headless Edge/Chrome.

The page and scripts are embedded as published. The test injects an event driver before
the closing body tag and installs validated recordings in the view. File dialogs are outside this test.
"""
import argparse
from hashlib import sha256
from html.parser import HTMLParser
import json
import math
from pathlib import Path
import subprocess
import tempfile
import re


DRIVER = r"""
(() => {
  const fixtures={};
  for (const element of document.querySelectorAll("script[data-fixture]")) {
    fixtures[element.dataset.fixture]=JSON.parse(element.textContent);
    element.remove();
  }
  const {PRIMARY,COMPARISON}=fixtures;
  const out = document.createElement("pre");
  out.id = "control-result";
  document.body.append(out);
  const byId = id => document.getElementById(id);
  const input = (id, value) => {
    byId(id).value = String(value);
    byId(id).dispatchEvent(new Event("input", {bubbles:true}));
  };
  try {
    const result = {};
    recording = WeatherRecording.validate(PRIMARY);
    draw();
    result.initial_status = byId("status").textContent;
    result.planet_titles = [];
    for (let i=0; i<4; i++) {
      input("body",i);
      result.planet_titles.push(byId("maptitle").textContent);
    }
    input("body",1); input("field",4); input("frame",2);
    result.selected_field = byId("maptitle").textContent;
    result.selected_time = byId("time").textContent;
    const canvas=byId("map"), rect=canvas.getBoundingClientRect();
    canvas.dispatchEvent(new MouseEvent("click",{bubbles:true,clientX:rect.left+.75*rect.width,
        clientY:rect.top+.375*rect.height}));
    result.pointer_sample=byId("coordinate").textContent;
    canvas.focus();
    for (const key of ["ArrowRight","ArrowUp"]) {
      canvas.dispatchEvent(new KeyboardEvent("keydown", {key, bubbles:true, cancelable:true}));
    }
    result.keyboard_sample=byId("coordinate").textContent;
    comparison = WeatherRecording.validate(COMPARISON);
    draw();
    result.comparison_configuration=comparison.configuration;
    result.ferrum_comparison_delta_K=Array.from(byId("series").rows, r=>Number(r.cells[6].textContent));

    out.textContent=JSON.stringify(result);
  } catch(error) {
    out.textContent=JSON.stringify({error:String(error)});
  }
})();
"""


class Result(HTMLParser):
    def __init__(self):
        super().__init__()
        self.collect = False
        self.text = ""
    def handle_starttag(self, tag, attrs):
        if tag == "pre" and dict(attrs).get("id") == "control-result":
            self.collect=True
    def handle_endtag(self, tag):
        if tag=="pre":
            self.collect=False
    def handle_data(self, data):
        if self.collect:
            self.text+=data


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("browser",type=Path)
    parser.add_argument("comparison",type=Path)
    parser.add_argument("--output",type=Path)
    args=parser.parse_args()
    repo = Path(__file__).resolve().parents[3]
    page = repo/"Preview/Observatory"
    raw_primary=(page/"reference.json").read_text(encoding="utf-8")
    raw_comparison=args.comparison.read_text(encoding="utf-8")
    primary=json.loads(raw_primary)
    comparison=json.loads(raw_comparison)
    def run_browser():
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
            stage = Path(tmp)
            html = (page/"index.html").read_text(encoding="utf-8")
            for name in ("view.js","regional.js","data.js"):
                source = (page/name).read_text(encoding="utf-8")
                tag = '<script src="'+name+'"></script>'
                html = html.replace(tag, "<script>"+source+"</script>")
            fixtures = "".join('<script type="application/json" data-fixture="'+name+'">'+
                               value.replace("<", chr(92)+"u003c")+"</script>"
                               for name,value in (("PRIMARY",raw_primary),("COMPARISON",raw_comparison)))
            html = html.replace("</body>",fixtures+"<script>"+DRIVER+"</script></body>")
            path = stage/"x.html"
            path.write_text(html, encoding="utf-8")
            cmd = [str(args.browser),"--headless=new","--disable-gpu","--disable-extensions","--no-first-run",
                   "--user-data-dir="+str(stage/"p"),"--virtual-time-budget=1000","--dump-dom",path.as_uri()]
            process = subprocess.run(cmd,input=b"",capture_output=True,timeout=45,check=True)
            parsed = Result()
            parsed.feed(process.stdout.decode("utf-8"))
            if not parsed.text:
                raise RuntimeError("Browser returned no completed control report")
            result = json.loads(parsed.text)
            if "error" in result:
                raise RuntimeError(result["error"])
            return result
    result = run_browser()
    for descriptor,body in zip(result["planet_titles"],primary["bodies"],strict=True):
        assert descriptor.startswith(body["name"]),descriptor
    assert "Surface pressure" in result["selected_field"] and result["selected_time"]=="9.5 h"
    def position(label):
        vals=re.search(r"(-?[\d.]+). latitude, (-?[\d.]+). longitude",label)
        return [float(vals[1]),float(vals[2])]
    point,keyboard=position(result["pointer_sample"]),position(result["keyboard_sample"])
    assert abs(point[0]-22.5)<1. and abs(point[1]-90.)<1.,point
    assert all(math.isclose(b-a,5.,abs_tol=.01) for a,b in zip(point,keyboard))

    def mean(frame):
        return sum(c[0] for c in frame["cells"])/len(frame["cells"])
    for a,b,shown in zip(primary["bodies"][1]["frames"],comparison["bodies"][1]["frames"],
                         result["ferrum_comparison_delta_K"],strict=True):
        assert a["time_s"]==b["time_s"]
        assert math.isclose(mean(a)-mean(b),shown,rel_tol=5.1e-4,abs_tol=2e-11)

    result["primary_sha256"]=sha256((page/"reference.json").read_bytes()).hexdigest()
    result["comparison_sha256"]=sha256(args.comparison.read_bytes()).hexdigest()
    result["mode"]="validated recording objects and synthetic browser control events"
    result["browser_executable"]=args.browser.name
    result["map_raster"] = "native canvas"
    out=json.dumps(result,indent=2,ensure_ascii=True)+"\n"
    if args.output:
        args.output.write_text(out,encoding="utf-8")
    else:
        print(out)


if __name__=="__main__":
    main()

