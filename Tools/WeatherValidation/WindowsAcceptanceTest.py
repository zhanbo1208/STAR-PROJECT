"""Host regression for packaged restart and city-route acceptance evidence."""
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from WindowsAcceptance import EXPRESS_TEST, RESTART_CASES, check_express_route, check_restarts, check_suite, package_inputs, run_game_tests


RUN = "0539eda1627b"
SUCCESS = "LogAutomationController: Display: Test Completed. Result={Success} Name={ProcessRestart} Path={StarProject.Journal.ProcessRestart}"


class PackageInputsTest(unittest.TestCase):
    def test_missing_map_and_unhydrated_assets_are_separate(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            content = root / "Content"
            content.mkdir()
            (content / "Noise.uasset").write_bytes(b"version https://git-lfs.github.com/spec/v1\n")
            (content / "Local.uasset").write_bytes(b"cooked-source-bytes")
            tracked = b"Content/Map.umap\0Content/Noise.uasset\0Content/Notes.txt\0"
            with patch("WindowsAcceptance.subprocess.check_output", return_value=tracked):
                self.assertEqual(package_inputs(root), {"assets": 3, "missing": ["Content/Map.umap"],
                                                        "lfs_pointers": ["Content/Noise.uasset"]})


class RestartEvidenceTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.directory = Path(directory.name)
        for site, phase in RESTART_CASES:
            self.write_log(site, phase, self.marker(site, phase) + "\n" + SUCCESS)

    def marker(self, site, phase, run=RUN):
        return f"[2026.12.02-11.45.01:010][ 36]LogTemp: Display: SurveyRestartExercised Site={site} Phase={phase} Profile={run}{site}"

    def write_log(self, site, phase, message):
        path = self.directory / f"Restart-{RUN}-{site}-{phase}.log"
        path.write_text(message + "\n", encoding="utf-16" if phase == "Read" else "utf-8-sig")

    def test_all_six_phases_in_both_encodings(self):
        evidence = check_restarts(self.directory, RUN)
        self.assertEqual(evidence["processes_passed"], 6)
        self.assertEqual(set(evidence["logs"]), {f"{s}-{p}" for s, p in RESTART_CASES})

    def test_unphased_suite_success(self):
        # The engine intentionally allows this ordinary-suite invocation to succeed.
        self.write_log("Port", "Read", "Cross-process case requires a phase and isolated profile\n" + SUCCESS)
        with self.assertRaisesRegex(RuntimeError, "phase marker"):
            check_restarts(self.directory, RUN)

    def test_swapped_site_phase_or_profile(self):
        for marker in (self.marker("Port", "Read"), self.marker("Field", "Write"),
                       self.marker("Field", "Read", "deadbeef00")):
            with self.subTest(marker=marker):
                self.write_log("Field", "Read", marker + "\n" + SUCCESS)
                with self.assertRaisesRegex(RuntimeError, "phase marker"):
                    check_restarts(self.directory, RUN)

    def test_stale_run_files(self):
        path = self.directory / f"Restart-{RUN}-Orbit-Write.log"
        path.rename(self.directory / "Restart-deadbeef00-Orbit-Write.log")
        with self.assertRaises(FileNotFoundError):
            check_restarts(self.directory, RUN)

    def test_ambiguous_results_and_incomplete_run(self):
        marker = self.marker("Port", "Write")
        for text in (marker, marker + "\n" + SUCCESS + "\n" + SUCCESS.replace("{Success}", "{Fail}"),
                     "\n".join((marker, marker, SUCCESS))):
            with self.subTest(text=text):
                self.write_log("Port", "Write", text)
                with self.assertRaises(RuntimeError):
                    check_restarts(self.directory, RUN)


class ExpressEvidenceTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory(prefix="Star acceptance ")
        self.addCleanup(directory.cleanup)
        self.directory = Path(directory.name)
        self.report = self.directory / "index.json"
        self.csv = self.directory / "frametimes.csv"
        self.rows = ["0,01-Ride,5", "1,01-Ride,6", "2,07-LiftMenu,7", "3,08-LiftArrival,8",
                     "4,GlassBridge,9", "5,14-Dispatch,10", "6,15-Journal,11"]
        self.report.write_text(json.dumps({"tests": [{"fullTestPath": EXPRESS_TEST, "state": "Success"}]}))

    def write_rows(self, rows):
        self.csv.write_text("time,section,frame\n" + "\n".join(rows), encoding="utf-8-sig")

    def test_paired_report_and_complete_route(self):
        self.write_rows(self.rows)
        self.assertEqual(check_suite(self.directory, {EXPRESS_TEST})["passed"], 1)
        result = check_express_route(self.csv)
        self.assertEqual((result["samples"], result["duration_seconds"]), (7, 6.))
        self.assertEqual(result["milestones"][-1], "15-Journal")

    def test_unphased_express_success_has_no_motion_evidence(self):
        self.assertEqual(check_suite(self.directory, {EXPRESS_TEST})["passed"], 1)
        with self.assertRaises(FileNotFoundError):
            check_express_route(self.csv)

    def test_partial_route_or_invalid_time(self):
        for rows in (self.rows[:-1], self.rows[1:3] + self.rows[4:], self.rows[:-1] + ["nan,15-Journal,11"],
                     self.rows[:-1] + ["4.5,15-Journal,9"]):
            with self.subTest(rows=rows):
                self.write_rows(rows)
                with self.assertRaises(RuntimeError):
                    check_express_route(self.csv)

    def test_metrics_do_not_override_failed_game_assertion(self):
        self.write_rows(self.rows)
        check_express_route(self.csv)
        self.report.write_text(json.dumps({"tests": [{"fullTestPath": EXPRESS_TEST, "state": "Fail"}]}))
        with self.assertRaisesRegex(RuntimeError, "Unsuccessful tests"):
            check_suite(self.directory, {EXPRESS_TEST})

    def test_dedicated_process_arguments_preserve_paths_with_spaces(self):
        route = self.directory / "express-route"
        with patch("WindowsAcceptance.run_logged") as run:
            run_game_tests("C:/Game Build/StarProject.exe", self.directory, "express", EXPRESS_TEST,
                           RUN + "Express", 20, f'-RouteAudit="{route}" -SurfaceMetricsOnly')
        command, capture, minutes = run.call_args[0]
        self.assertIn(f'-ExecCmds="Automation RunTests {EXPRESS_TEST}"', command)
        self.assertIn(f'-RouteAudit="{route}" -SurfaceMetricsOnly', command)
        self.assertIn(f'-ReportExportPath="{self.directory / "express-report"}"', command)
        self.assertIn(f"-SurveyTestProfile={RUN}Express", command)
        self.assertEqual((capture, minutes), (self.directory / "express-process.log", 20))


if __name__ == "__main__":
    unittest.main()
