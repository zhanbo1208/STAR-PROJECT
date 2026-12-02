"""Host regression for the six packaged restart log checks."""
from pathlib import Path
import tempfile
import unittest

from WindowsAcceptance import RESTART_CASES, check_restarts


RUN = "0539eda1627b"
SUCCESS = "LogAutomationController: Display: Test Completed. Result={Success} Name={ProcessRestart} Path={StarProject.Journal.ProcessRestart}"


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


if __name__ == "__main__":
    unittest.main()
