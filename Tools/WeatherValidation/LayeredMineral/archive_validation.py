"""Fresh-process snapshot continuation, alternating slots, and atomic rejection probes."""
import hashlib
import struct
import subprocess


def fnv(data):
    value = 14695981039346656037
    for byte in data:
        value = ((value ^ byte) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return value


def verify_archive(executable, workspace):
    def invoke(mode, body, rings, steps, input_file, out):
        return subprocess.run([executable, mode, str(body), str(rings), str(steps),
                               str(input_file), str(out)], capture_output=True, timeout=60)
    def checked(*args):
        run = invoke(*args)
        if run.returncode:
            raise RuntimeError(run.stderr.decode(errors="replace"))
    report = {"archive_schema": 1, "configuration": 1, "paired_restarts": []}
    for body, rings in [(0, 6), (1, 12), (2, 24)]:
        direct, checkpoint, resumed = [workspace / name for name in ["direct.bin", "checkpoint.bin", "resumed.bin"]]
        checked("start", body, rings, 270, "-", direct)
        checked("start", body, rings, 87, "-", checkpoint)
        checked("resume", body, rings, 183, checkpoint, resumed)
        assert direct.read_bytes() == resumed.read_bytes(), "fresh-process continuation mismatch"
        report["paired_restarts"].append({"body": body, "rings": rings, "checkpoint_tick": 87,
                    "end_tick": 270, "archive_bytes": resumed.stat().st_size,
                    "end_sha256": hashlib.sha256(resumed.read_bytes()).hexdigest()})
    body, rings = 1, 12
    prior, newest, bad, recovered = [workspace / name for name in ["slotA", "slotB", "bad", "recovered"]]
    checked("start", body, rings, 87, "-", prior)
    checked("start", body, rings, 89, "-", newest)
    baseline = prior.read_bytes()
    n = 2*rings*rings+2
    side_start = 40+8*n*12

    def rewrite(original, offset, fmt, value, rebind=False):
        blob = bytearray(original)
        struct.pack_into("<"+fmt,blob,offset,value)
        if rebind:
            struct.pack_into("<Q",blob,32,fnv(blob[12:32]+blob[40:side_start]))
        struct.pack_into("<Q",blob,len(blob)-8,fnv(blob[:-8]))
        return blob

    cases = {
        "truncated": baseline[:500],
        "trailing_data": baseline+b"x",
        "corrupt_checksum": baseline[:-1]+bytes([baseline[-1]^255]),
        "wrong_schema": rewrite(baseline,8,"I",2),
        "unknown_configuration": rewrite(baseline,12,"I",9),
        "incorrect_body": rewrite(baseline,16,"I",2),
        "incorrect_shape": rewrite(baseline,20,"I",24),
        "epoch_out_of_range": rewrite(baseline,24,"Q",2**63),
        "different_epoch_same_parent": rewrite(baseline,24,"Q",88),
        "parent_fingerprint": rewrite(baseline,32,"Q",0),
        "invalid_gas_after_rebinding": rewrite(baseline,40,"d",-1.,True),
        "invalid_temperature_contrast": rewrite(baseline,side_start,"d",1e12),
        "nonfinite_wind": rewrite(baseline,side_start+8,"d",float("nan")),
        "negative_grain_stock": rewrite(baseline,side_start+24,"d",-0.001),
        "nonfinite_grain_stock": rewrite(baseline,side_start+40,"d",float("inf")),
    }
    for name, candidate in cases.items():
        bad.write_bytes(candidate)
        checked("reject", body, rings, 0, bad, "-")
    broken = newest.read_bytes()[:100]
    newest.write_bytes(broken)
    # Validate the newest complete slot first and retry the older immutable slot on failure.
    for slot in (newest, prior):
        run = invoke("resume",body,rings,183,slot,recovered)
        if run.returncode == 0: break
    assert slot == prior, "unexpected fallback generation"
    direct = workspace / "reference-recovery.bin"
    checked("start",body,rings,270,"-",direct)
    assert recovered.read_bytes() == direct.read_bytes()
    report["atomic_rejections"] = list(cases)
    report["recovered_from_tick"] = 87
    report["recovered_sha256"] = hashlib.sha256(recovered.read_bytes()).hexdigest()
    return report

