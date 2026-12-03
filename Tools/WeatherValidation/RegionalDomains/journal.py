"""Versioned, alternating-slot, single-writer host journal for a whole coupled tick."""
import hashlib
import json
import math
import os
from pathlib import Path
import tempfile

from coupling import DT, require


def canonical(value):
    return json.dumps(value, sort_keys=True, allow_nan=False, separators=(",", ":")).encode("utf-8")


def unique(pairs):
    result = {}
    for key, val in pairs:
        require(key not in result, "Duplicate JSON key")
        result[key] = val
    return result


def encode(state):
    return canonical({"state":state, "sha256":hashlib.sha256(canonical(state)).hexdigest()})


def decode(data, model):
    require(len(data) <= 8*1024*1024, "Oversized journal")
    payload = json.loads(data, object_pairs_hook=unique)
    require(isinstance(payload,dict) and set(payload)=={"state","sha256"}, "Invalid envelope")
    require(hashlib.sha256(canonical(payload["state"])).hexdigest()==payload["sha256"], "Checksum error")
    model.validate(payload["state"])
    return payload["state"]


def slots(directory):
    root = Path(directory)
    return [root / ("regional-%d.json" % i) for i in (0,1)]


def valid_slots(directory, model):
    candidates = []
    for path in slots(directory):
        try:
            with path.open("rb") as stream:
                value = decode(stream.read(8*1024*1024+1), model)
        except (OSError, ValueError, TypeError, OverflowError, RecursionError, UnicodeError):
            continue
        candidates.append((value["tick"],path,value))
    return sorted(candidates,key=lambda item: item[0],reverse=True)


def write(directory, model):
    directory = Path(directory)
    directory.mkdir(exist_ok=True,parents=True)
    model.validate(model.state)
    existing = valid_slots(directory,model)
    if existing and existing[0][0] >= model.state["tick"]:
        if existing[0][2] == model.state:
            return existing[0][1]
        raise ValueError("Journal write must advance past the latest valid tick")
    a, b = slots(directory)
    destination = b if existing and existing[0][1] == a else a
    data = encode(model.state)
    with tempfile.NamedTemporaryFile(dir=directory,delete=False) as stream:
        temp = Path(stream.name)
        try:
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
        except BaseException:
            stream.close()
            temp.unlink(missing_ok=True)
            raise
    try:
        os.replace(temp,destination)
    finally:
        temp.unlink(missing_ok=True)
    return destination


def recover(directory, model):
    candidates = valid_slots(directory,model)
    require(bool(candidates), "No valid regional journal")
    model.restore(candidates[0][2])
    return candidates[0][0]


def migrate_redbank1(path, model):
    """Import the older text probe with the same forcing, while leaving the new site dormant."""
    tokens = Path(path).read_text().split()
    require(len(tokens)==5+model.native.count+26 and tokens[0]=="RedbankReplay1", "Invalid legacy layout")
    frac, seconds, imp, exp = float(tokens[1]),int(tokens[2]),float(tokens[3]),float(tokens[4])
    require(frac in {.01,1.} and model.config=="legacy-fraction-"+format(frac,"g"), "Legacy config mismatch")
    require(seconds>=0 and seconds%DT==0, "Cannot migrate during exchange")
    tick = seconds//DT
    parent = list(map(float,tokens[5:5+model.native.count]))
    stock = list(map(float,tokens[-26:]))
    # Build from a new configuration, never inherit current session values.
    from coupling import Coupled
    value = Coupled(model.native,model.config).state
    value["tick"], value["parent"] = tick,parent
    for d in value["domains"]:
        d["tick"] = tick
    value["domains"][0].update(stock=stock, flux=[imp,exp])
    value["domains"][1]["active"] = False
    value["ledger"][model.cells.index(model.native.inlet)][0] = imp
    value["ledger"][model.cells.index(model.native.outlet)][1] = exp
    model.restore(value)
