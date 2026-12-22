"""Regression checks for non-interactive development command formation."""
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import Mock, patch

from windows_run import (
    _OUTPUT_LIMIT_BYTES, _direct_windows_command_line_fits, _output_stop_reason, _unattended_ctest,
)


class DirectWindowsCommandEnvelope(unittest.TestCase):
    def test_limit_counts_terminating_nul(self):
        self.assertTrue(_direct_windows_command_line_fits("a" * 32766))
        self.assertFalse(_direct_windows_command_line_fits("a" * 32767))

    def test_supplementary_character_consumes_two_wide_code_units(self):
        suffix = "\U0001F680"
        self.assertTrue(_direct_windows_command_line_fits("a" * 32764 + suffix))
        self.assertFalse(_direct_windows_command_line_fits("a" * 32765 + suffix))

    def test_actual_rendered_quotes_count_toward_limit(self):
        command = ["tool.exe", ("a" * 32753) + " b"]
        self.assertEqual(len(subprocess.list2cmdline(command)), 32766)
        self.assertTrue(_direct_windows_command_line_fits(subprocess.list2cmdline(command)))
        command[1] += "a"
        self.assertFalse(_direct_windows_command_line_fits(subprocess.list2cmdline(command)))

    def test_win32_path_surrogate_code_units_are_not_reencoded_or_rejected(self):
        suffix = "\ud800"
        self.assertTrue(_direct_windows_command_line_fits("a" * 32765 + suffix))
        self.assertFalse(_direct_windows_command_line_fits("a" * 32766 + suffix))


class CTestArguments(unittest.TestCase):
    def test_direct_invocation(self):
        command = [r"C:\Build Tools\bin\CTest.exe", "--output-on-failure"]
        _unattended_ctest(command)
        self.assertEqual(command[-2:], ["--interactive-debug-mode", "0"])
        again = command.copy()
        _unattended_ctest(again)
        self.assertEqual(again, command)

    def test_forwarded_environment(self):
        command = [r"C:\Tools\cmake.exe", "-E", "env", "--unset=KEY",
                   "--modify", "PATH=path_list_prepend:C:/Tools", "EXTRA=1", "--",
                   r"C:\Tools\ctest.exe", "-C", "Release"]
        original = command.copy()
        _unattended_ctest(command)
        self.assertEqual(command, original + ["--interactive-debug-mode", "0"])

    def test_interactive_option_is_overridden_before_forwarded_arguments(self):
        command = [r"C:\Tools\ctest.exe", "--interactive-debug-mode", "1", "--",
                   "--interactive-debug-mode", "1"]
        _unattended_ctest(command)
        self.assertEqual(command[1:], ["--interactive-debug-mode", "1",
                                       "--interactive-debug-mode", "0", "--",
                                       "--interactive-debug-mode", "1"])

    def test_nested_cmake_wrappers(self):
        command = [r"C:\Tools\cmake.exe", "-E", "env", "EXTRA=1", "--",
                   "cmake", "-E", "time", "cmake.exe", "-E", "chdir", r"E:\Build Files",
                   "ctest", "-R", "^bounded_native_"]
        original = command.copy()
        _unattended_ctest(command)
        self.assertEqual(command, original + ["--interactive-debug-mode", "0"])

    def test_build_tool_arguments_remain_unchanged(self):
        command = [r"C:\Tools\ctest.exe", "--build-and-test", "source", "build",
                   "--build-options", "-Dfoo=bar", "--test-command", "tool", "-V"]
        _unattended_ctest(command)
        self.assertEqual(command[4:], ["--interactive-debug-mode", "0",
                                      "--build-options", "-Dfoo=bar", "--test-command", "tool", "-V"])

    def test_forwarded_ctest_is_also_noninteractive(self):
        command = [r"C:\Tools\ctest.exe", "--build-and-test", "source", "build",
                   "--build-options", "-Dfoo=bar", "--test-command", "cmake", "-E", "time",
                   "ctest", "--interactive-debug-mode", "1", "--", "test-arg"]
        override = ["--interactive-debug-mode", "0"]
        expected = command[:4] + override + command[4:-2] + override + command[-2:]
        _unattended_ctest(command)
        self.assertEqual(command, expected)
        _unattended_ctest(command)
        self.assertEqual(command, expected)

    def test_passed_through_ctest_text_is_not_a_command(self):
        command = [r"C:\Tools\ctest.exe", "--", "--test-command", "ctest"]
        expected = command[:1] + ["--interactive-debug-mode", "0"] + command[1:]
        _unattended_ctest(command)
        self.assertEqual(command, expected)

    def test_other_commands_are_never_rewritten(self):
        for command in (
            [r"C:\Tools\other.exe", r"C:\Tools\ctest.exe"],
            [r"C:\Tools\cmake.exe", "-E", "env", "--", "other.exe", "ctest.exe"],
            [r"C:\Tools\cmake.exe", "-E", "env", "--modify"],
            [r"C:\Tools\cmake.exe", "-E", "chdir"],
            [r"C:\Tools\cmake.exe", "-E", "time"],
        ):
            with self.subTest(command=command):
                original = command.copy()
                _unattended_ctest(command)
                self.assertEqual(command, original)


class PostExitGrace(unittest.TestCase):
    def test_cleanup_request_is_distinct_from_subsequent_retirement(self):
        from windows_run import _finish_exit_grace

        for active, outcome in ((0, "inactive"), (1, "cleanup_accepted"), (3, "cleanup_accepted")):
            with self.subTest(active=active):
                report = {"residual_children": 0, "tree_retired": False}
                request = Mock()
                _finish_exit_grace(report, active, request)
                self.assertEqual(report["post_exit_grace"], outcome)
                self.assertEqual(report["residual_children"], active)
                self.assertFalse(report["tree_retired"])
                if active:
                    request.assert_called_once_with()
                else:
                    request.assert_not_called()

    def test_unconfirmed_cleanup_preserves_count_and_error(self):
        from windows_run import _finish_exit_grace

        report = {"residual_children": 0, "tree_retired": False}
        failure = OSError("cleanup refused")
        request = Mock(side_effect=failure)
        with self.assertRaises(OSError) as caught:
            _finish_exit_grace(report, 2, request)
        request.assert_called_once_with()
        self.assertIs(caught.exception, failure)
        self.assertEqual(report["post_exit_grace"], "cleanup_unconfirmed")
        self.assertEqual(report["residual_children"], 2)
        self.assertFalse(report["tree_retired"])


class OutputBudget(unittest.TestCase):
    def test_inherited_output_is_measured_independently_of_the_read_position(self):
        with tempfile.TemporaryDirectory(prefix="flitzfs-development-log-") as directory:
            root = Path(directory)
            output = root / "process.log"
            with output.open("xb", buffering=0) as supervisor, output.open("ab") as child:
                child.truncate(_OUTPUT_LIMIT_BYTES)
                self.assertIsNone(_output_stop_reason(supervisor, root, 0))
                child.write(b"x")
                child.flush()
                self.assertEqual(supervisor.tell(), 0)
                self.assertEqual(_output_stop_reason(supervisor, root, 0), "output limit")

    def test_reserve_is_checked_for_an_otherwise_admitted_log(self):
        with tempfile.TemporaryDirectory(prefix="flitzfs-development-log-") as directory:
            root = Path(directory)
            with (root / "process.log").open("xb", buffering=0) as log, \
                 patch("windows_run.shutil.disk_usage") as usage:
                usage.return_value.free = 7
                self.assertIsNone(_output_stop_reason(log, root, 6))
                self.assertEqual(_output_stop_reason(log, root, 7), "development-output free-space reserve")


if __name__ == "__main__":
    unittest.main()
