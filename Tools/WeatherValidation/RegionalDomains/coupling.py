"""Host-only two-way operator. All stock and flux values are kilograms unless named otherwise."""
from array import array
from copy import deepcopy
import math
import sys

from native import Native

DT = 15
BODY = 1
SCHEMA = 1
CONFIGS = {"terrain-exp3-v1", "terrain-exp3-uncorrected-v1", "legacy-fraction-0.01", "legacy-fraction-1"}
IDS = ("redbank", "sheltered-basin")
INITIAL = {"redbank": 320., "sheltered-basin": 0.}


def nonnegative(x):
    return type(x) in (int, float) and math.isfinite(x) and x >= 0


def require(condition, message):
    if not condition:
        raise ValueError(message)


def close(a, b):
    # Cumulative totals add in a different order from the 0.2 s road updates.
    return math.isclose(a, b, rel_tol=2e-13, abs_tol=2e-9)


def allocate(demands, available):
    """Allocate the start-of-tick donor once. Keys are stable domain/face IDs."""
    require(nonnegative(available) and all(nonnegative(x) for x in demands.values()), "Invalid demand")
    total = math.fsum(demands.values())
    scale = min(1., available / total) if total else 1.
    remaining = available
    grants = {}
    for key in sorted(demands):
        grants[key] = min(remaining, demands[key] * scale)
        remaining -= grants[key]
    return grants


def valley(values, wind, column, available):
    # Synthetic 72 x 30 x 8 m basin, sheltered outlet with 0.35 wind exposure.
    # 1 mm/s settling and a 0.7 m/s slope-drainage scenario are prescribed inputs.
    along = 0.7 + .35 * abs(wind)
    imported = min(available, column * 30. * along * DT)
    removal = along / 72. + .001 / 8.
    decay = -math.expm1(-DT * removal)
    # Exact integral of dA/dt = I/dt - k A with constant inlet flux.
    retained = imported * decay / (DT * removal)
    outgoing = values[0] * decay + (imported - retained)
    exported = outgoing * (along / 72.) / removal
    settled = outgoing * (.001 / 8.) / removal
    return [values[0] * (1. - decay) + retained, values[1] + settled], (imported, exported)


class Coupled:
    def __init__(self, native: Native, config="terrain-exp3-v1"):
        require(config in CONFIGS, "Unknown experimental configuration")
        self.native, self.config = native, config
        self.cells = sorted({native.inlet, native.outlet})
        # A second, disjoint footprint uses the same coarse donor. Its outlet
        # drains back into that cell, while the ore road may cross the equator.
        self.faces = {"redbank": (native.inlet, native.outlet),
                      "sheltered-basin": (native.inlet, native.inlet)}
        self.state = dict(schema=SCHEMA, config=config, body=BODY, rings=native.rings, tick=0,
                          parent=list(native.initial), roundoff_kg=[0. for _ in self.cells], ledger=[[0., 0.] for _ in self.cells],
                          domains=[
                              dict(id="redbank", active=True, tick=0, flux=[0., 0.],
                                   stock=[320., 0.] + [0.] * 24),
                              dict(id="sheltered-basin", active=True, tick=0, flux=[0., 0.],
                                   stock=[0., 0.]),
                          ])

    def validate(self, v):
        require(isinstance(v, dict) and set(v)==set(self.state), "Invalid root record")
        for key, expected in (("config",self.config),("schema",SCHEMA),("body",BODY),("rings",self.native.rings)):
            require(type(v[key]) is type(expected) and v[key] == expected, "Wrong " + key)
        tick = v["tick"]
        require(type(tick) is int and 0 <= tick <= (2**53 // DT), "Invalid clock")
        parent = v["parent"]
        require(isinstance(parent,list) and len(parent)==self.native.count and
                all(type(x) in (int,float) and math.isfinite(x) for x in parent), "Invalid parent data")
        self.native.wind(array("d", parent))
        require(isinstance(v["domains"],list) and len(v["domains"])==len(IDS), "Invalid domain count")
        expected_ledger = {c: [[], []] for c in self.cells}
        for domain, name in zip(v["domains"], IDS):
            require(isinstance(domain,dict) and set(domain)=={"id","active","tick","flux","stock"} and
                    domain["id"] == name and type(domain["active"]) is bool and
                    type(domain["tick"]) is int and domain["tick"]==tick, "Invalid domain identity or tick")
            flux, stock = domain["flux"], domain["stock"]
            require(isinstance(flux,list) and len(flux)==2 and all(map(nonnegative,flux)), "Invalid domain flux")
            require(isinstance(stock,list) and len(stock)==(26 if name=="redbank" else 2) and
                    all(map(nonnegative,stock)), "Invalid domain stocks")
            require(close(math.fsum(stock), INITIAL[name]+(flux[0]-flux[1])), "Domain stock/flux mismatch")
            for side, cell in enumerate(self.faces[name]):
                expected_ledger[cell][side].append(flux[side])
        corrections = v["roundoff_kg"]
        require(isinstance(corrections,list) and len(corrections)==len(self.cells), "Invalid correction count")
        for cell, correction in zip(self.cells,corrections):
            # The parent evolves after booking. Bound the saved remainder by a conservative
            # fraction of cell inventory, including an absolute floor for very sparse donors.
            column = parent[12*cell+7]
            require(type(correction) in (int,float) and math.isfinite(correction) and
                    abs(correction)<=max(1e-9,1e-12*column*self.native.area), "Invalid sub-ulp stock")
        ledgers = v["ledger"]
        require(isinstance(ledgers,list) and len(ledgers)==len(self.cells), "Invalid parent ledger")
        for cell, measured in zip(self.cells, ledgers):
            require(isinstance(measured,list) and len(measured)==2 and all(map(nonnegative,measured)), "Invalid face ledger")
            require(all(close(measured[i],math.fsum(expected_ledger[cell][i])) for i in (0,1)), "Parent/local ledger mismatch")

    def restore(self, v):
        self.validate(v)
        self.state = deepcopy(v)

    def activate(self, name, enabled):
        require(name in IDS and type(enabled) is bool, "Unknown activation")
        self.state["domains"][IDS.index(name)]["active"] = enabled

    def local(self, d, start, wind, column, grant):
        if d["id"]=="redbank":
            factor = self.native.capture if self.config.startswith("terrain-exp3") else float(self.config.rsplit("-",1)[1])
            return self.native.road(d["stock"],d["flux"],start,wind,factor*column,grant)
        # Uniform capture in a synthetic 8 m layer at 6 m above the parent datum.
        height = self.native.parent_height
        factor = math.exp(-6./height)*(-math.expm1(-8./height))
        return valley(d["stock"], wind, factor*column, grant)

    def step(self):
        """Stage all local changes, book each parent once, advance it, then publish."""
        current = self.state
        parent = array("d",current["parent"])
        wind, area = self.native.wind(parent), self.native.area
        start = current["tick"]*DT
        columns = {cell: parent[12*cell+7] for cell in self.cells}
        balances = {c: max(0., columns[c]*area + current["roundoff_kg"][i])
                    for i,c in enumerate(self.cells)}
        active = [d for d in current["domains"] if d["active"]]
        trial, requests = {}, {cell: {} for cell in self.cells}
        for d in active:
            name = d["id"]
            donor = self.faces[name][0]
            trial[name] = self.local(d,start,wind,columns[donor],sys.float_info.max)
            requests[donor][name] = trial[name][1][0]
        grants = {}
        for cell, demands in requests.items():
            grants.update(allocate(demands,balances[cell]))
        staged = deepcopy(current["domains"])
        increments = {c: [[], []] for c in self.cells}
        for d in staged:
            d["tick"] += 1
            if not d["active"]:
                continue
            name = d["id"]
            src, dst = self.faces[name]
            after, (imp, exp) = trial[name]
            if grants[name] < imp:
                after, (imp, exp) = self.local(d,start,wind,columns[src],grants[name])
            require(imp <= grants[name]+4*math.ulp(grants[name]) and nonnegative(imp) and nonnegative(exp),
                    "Domain exceeded its donor reservation")
            d["stock"] = after
            d["flux"] = [d["flux"][0]+imp,d["flux"][1]+exp]
            increments[src][0].append(imp)
            increments[dst][1].append(exp)
        ledgers, residuals, corrections = [], [], []
        for i, cell in enumerate(self.cells):
            imp, exp = map(math.fsum,increments[cell])
            # Accumulate by face before converting kg to the parent's kg/m2.
            before = columns[cell]
            require(imp <= balances[cell]+4*math.ulp(balances[cell]), "Donor overdraw")
            carried = current["roundoff_kg"][i]
            if self.config == "terrain-exp3-v1":
                desired = math.fsum([exp,-imp,carried])
                new = max(0.,before+desired/area)
                committed = (new-before)*area
                correction = desired-committed
            else:
                # Preserve the legacy probe's addition order for exact replay.
                new = max(0.,before-imp/area) + exp/area
                committed = (new-before)*area
                correction = 0.
            corrections.append(correction)
            parent[12*cell+7] = new
            residuals.append(math.fsum([committed,correction,-carried,imp,-exp]))
            ledgers.append([current["ledger"][i][0]+imp,current["ledger"][i][1]+exp])
        self.native.step(parent,start)
        candidate = {**current, "tick": current["tick"]+1, "domains":staged,
                     "parent":list(parent), "ledger":ledgers, "roundoff_kg":corrections}
        self.validate(candidate)
        self.state = candidate
        return math.fsum(residuals)
