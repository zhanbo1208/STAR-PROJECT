"""Regression tests for host replay accounting and descendant-process timeouts."""
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import unittest
from unittest import mock

import run


class ReplayTests(unittest.TestCase):
    def test_nonzero_and_missing_output_are_failures(self):
        with tempfile.TemporaryDirectory() as tmp:
            dest=Path(tmp)
            scripts=dest/"scripts"
            scripts.mkdir()
            (scripts/"bad.py").write_text("raise SystemExit(19)\n",encoding="utf8")
            (scripts/"empty.py").write_text("pass\n",encoding="utf8")
            with mock.patch.object(run,"TOOLS",scripts):
                failure=run.run_gate(run.Gate("bad","quick",5,"py","bad.py"),dest,None,None,None)
                missing=run.run_gate(run.Gate("empty","quick",5,"py","empty.py",outputs=("data.csv",)),
                                     dest,None,None,None)
                blocked=run.run_gate(run.Gate("absent","quick",5,"py","absent.py"),dest,None,None,None)
            self.assertEqual((failure["status"],failure["exit_code"]),("FAIL",19))
            self.assertEqual(missing["status"],"FAIL")
            self.assertEqual(blocked["status"],"BLOCKED")

    def test_timeout_stops_child(self):
        with tempfile.TemporaryDirectory() as tmp:
            dest=Path(tmp)
            child="from pathlib import Path;import time;Path('ready').touch();time.sleep(3);Path('escaped').touch()"
            parent="import subprocess,sys,time;subprocess.Popen([sys.executable,'-c',sys.argv[1]]);time.sleep(20)"
            status=run.execute([sys.executable,"-c",parent,child],dest,dest/"timeout.log",
                               run.environment(None),1.5)
            self.assertIsNone(status)
            self.assertTrue((dest/"ready").exists(),"nested process never started")
            time.sleep(2)
            self.assertFalse((dest/"escaped").exists(),"timeout left an active descendant")


if __name__=="__main__":
    unittest.main()
