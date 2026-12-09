"""Static and shell-guard tests for the automatic Hetzner CD pipeline."""
import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "bin" / "deploy-hetzner"
ROLLBACK = ROOT / "bin" / "rollback-hetzner"
CI_GATE = ROOT / "bin" / "verify-main-ci"
TEST_SHA = "a" * 40
WORKFLOW = ROOT / ".github" / "workflows" / "deploy-hetzner.yml"


class DeploymentSafetyTests(unittest.TestCase):
    def test_deployment_script_parses_as_bash(self):
        subprocess.run(["bash", "-n", str(SCRIPT)], check=True)
        subprocess.run(["bash", "-n", str(ROLLBACK)], check=True)
        subprocess.run(["bash", "-n", str(CI_GATE)], check=True)

    def test_invalid_image_tag_is_rejected_before_any_changes(self):
        result = subprocess.run(
            ["bash", str(SCRIPT), "latest", "test-user"],
            cwd=ROOT, capture_output=True, text=True, check=False,
        )
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("immutable image tag", result.stderr)

    def test_rollback_rejects_bad_commit_without_changes(self):
        result = subprocess.run(
            ["bash", str(ROLLBACK), "not-a-commit"],
            cwd=ROOT, capture_output=True, text=True, check=False,
        )
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("invalid expected deployment SHA", result.stderr)

    def test_script_never_downs_database_or_removes_volumes(self):
        content = SCRIPT.read_text()
        self.assertIn("flock -n", content)
        self.assertIn("git merge --ff-only", content)
        self.assertIn("git reset --hard", content)
        self.assertIn("compose exec -T backup /bin/sh /backup.sh once", content)
        self.assertIn('docker pull "ghcr.io/0b-ivan/caw-server:$tag"', content)
        self.assertIn("up --no-deps --no-build", content)
        self.assertIn("server caddy", content)
        self.assertNotIn("docker compose down", content)
        self.assertNotIn("--volumes", content)
        self.assertNotIn("bin/smoke", content)
        self.assertNotIn("FLUSHALL", content)
        self.assertNotIn("DEL session:", content)
        rollback = ROLLBACK.read_text()
        self.assertIn("flock -n", rollback)
        self.assertIn("git reset --hard", rollback)
        self.assertIn("up --no-deps --no-build", rollback)
        self.assertNotIn("--volumes", rollback)

    def test_rooms_are_frozen_after_the_dump_and_before_any_change(self):
        content = SCRIPT.read_text()
        call = "\nfreezeRunningServer\n"
        self.assertEqual(content.count(call), 1)
        self.assertLess(content.index('docker pull "ghcr.io'), content.index(call))
        self.assertLess(content.index("/backup.sh once"), content.index(call))
        self.assertLess(content.index(call), content.index("changed=1"))
        self.assertLess(content.index("changed=1"), content.index("git merge --ff-only --quiet"))
        self.assertIn("http://127.0.0.1:8080/internal/quiesce", content)
        # No operator exceptions for specific old checkouts remain.
        for stale in ("e0990b10", "fc59685", "cc02372", "verify-offline-games",
                      "verify-legacy-rooms-idle", "sleep 60"):
            self.assertNotIn(stale, content)

    def freeze(self, quiesce_status, metrics="caw_sockets 0\ncaw_active_games 0\n"):
        """Run only freezeRunningServer from the real script against a fake docker."""
        content = SCRIPT.read_text()
        function = content[content.index("freezeRunningServer() {"):]
        function = function[:function.index("\n}\n") + 3]
        with tempfile.TemporaryDirectory() as directory:
            fake = Path(directory) / "docker"
            fake.write_text(
                "#!/usr/bin/env bash\n"
                'if [[ "$*" == *"/internal/quiesce"* ]]; then\n'
                '  printf %s "$CAW_TEST_QUIESCE"; [[ "$CAW_TEST_QUIESCE" != 000 ]]; exit\n'
                "fi\n"
                'if [[ "$*" == *"/metrics"* ]]; then printf "$CAW_TEST_METRICS"; exit 0; fi\n'
                "exit 3\n"
            )
            fake.chmod(0o755)
            env = os.environ.copy()
            env.update({
                "PATH": directory + os.pathsep + env["PATH"],
                "CAW_TEST_QUIESCE": quiesce_status,
                "CAW_TEST_METRICS": metrics,
            })
            script = "set -Eeuo pipefail\ncompose() { echo server-container; }\n"
            return subprocess.run(
                ["bash", "-c", script + function + "freezeRunningServer\n"],
                env=env, capture_output=True, text=True, check=False,
            )

    def test_freeze_confirmed_by_redis_allows_the_restart(self):
        result = self.freeze("200")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("confirmed by Redis", result.stdout)

    def test_unconfirmed_freeze_stops_the_deploy(self):
        for status in ("503", "403", "000"):
            result = self.freeze(status)
            self.assertEqual(result.returncode, 1, status)
            self.assertIn("nothing changed", result.stderr)

    def test_old_server_without_freeze_route_restarts_only_when_idle(self):
        self.assertEqual(self.freeze("404").returncode, 0)
        busy = self.freeze("404", "caw_sockets 2\ncaw_active_games 0\n")
        self.assertEqual(busy.returncode, 75)
        self.assertIn("DEFER", busy.stderr)
        offline = self.freeze("404", "caw_sockets 0\ncaw_active_games 1\n")
        self.assertEqual(offline.returncode, 75)
        unreadable = self.freeze("404", "garbage\n")
        self.assertEqual(unreadable.returncode, 1)

    def test_no_op_and_deferred_status_do_not_trigger_rollback(self):
        script = SCRIPT.read_text()
        workflow = WORKFLOW.read_text()
        # Two skip paths: desired SHA already deployed or superseded.
        self.assertEqual(script.count("exit 79"), 2)
        self.assertIn("SKIP: CAW already runs $tag", script)
        self.assertIn("SKIP: newer main commit is already checked out", script)
        self.assertIn('case "$result" in', workflow)
        for result in ("0)", "75)", "79)"):
            self.assertIn(result, workflow)
        self.assertIn('echo "changed=true" >> "$GITHUB_OUTPUT"', workflow)
        self.assertIn('echo "deferred=true" >> "$GITHUB_OUTPUT"', workflow)
        self.assertIn('echo "unchanged=true" >> "$GITHUB_OUTPUT"', workflow)
        self.assertIn("CAW: NOT DEPLOYED (deferred)", workflow)
        self.assertIn("CAW: UNCHANGED", workflow)
        self.assertIn("CAW: DEPLOYED", workflow)
        self.assertIn(
            "if: failure() && steps.rollout.outputs.changed == 'true' "
            "&& steps.wss.outcome == 'failure'",
            workflow,
        )
        # A newly installed release gets the full host/state test with one room.
        self.assertIn("if: steps.rollout.outputs.changed == 'true'", workflow)
        self.assertIn("node bin/hetzner-wss-check.mjs", workflow)

    def test_availability_probe_is_separate_and_read_only(self):
        workflow = WORKFLOW.read_text()
        self.assertNotIn("schedule:", workflow)
        self.assertNotIn("bootstrap-redis-backup", workflow)
        probe = (ROOT / ".github" / "workflows" / "probe-hetzner.yml").read_text()
        self.assertIn("schedule:", probe)
        self.assertIn("node bin/hetzner-wss-probe.mjs", probe)
        self.assertIn("https://caw.obivan.org/metrics", probe)
        self.assertIn('test "$metrics_status" = 404', probe)
        for forbidden in ("secrets.", "ssh ", "environment:", "/api/sessions",
                          "hetzner-wss-check", "packages: write"):
            self.assertNotIn(forbidden, probe)

    def test_session_free_probe_creates_no_redis_rooms(self):
        probe = (ROOT / "bin" / "hetzner-wss-probe.mjs").read_text()
        server = (ROOT / "server" / "src" / "net" / "Server.cpp").read_text()
        ci = (ROOT / ".github" / "workflows" / "ci.yml").read_text()

        self.assertIn("new URL('/ws/probe', origin)", probe)
        self.assertIn("'WSS probe timed out'", probe)
        self.assertIn("session-free WSS probe", probe)
        self.assertNotIn("POST", probe)
        self.assertNotIn("/api/sessions", probe)
        self.assertNotIn("hostToken", probe)
        self.assertIn('app.ws<SocketData>("/ws/probe"', server)
        self.assertLess(server.index("registerProbeSocket(app)"),
                        server.index("registerGameSocket(app, false)"))
        self.assertIn('if (!admitted(roomLimit_, response, request)) return;', server)
        self.assertIn("node bin/hetzner-wss-probe.mjs http://localhost:8080", ci)
        self.assertIn('test "$before" = "$after"', ci)

    def test_pipeline_gates_real_production_access(self):
        workflow = WORKFLOW.read_text()
        self.assertIn("push:\n    branches: [main]", workflow)
        self.assertNotIn("workflow_run:", workflow)
        self.assertIn("workflow_dispatch:", workflow)
        self.assertNotIn("vars.CAW_PRODUCTION_APPROVED", workflow)
        self.assertNotIn("vars.CAW_AUTO_DEPLOY", workflow)
        self.assertIn("github.repository == '0b-ivan/CAW'", workflow)
        self.assertIn("github.event_name == 'push'", workflow)
        self.assertNotIn("github.event_name == 'schedule'", workflow)
        self.assertIn("git show '$DEPLOY_SHA:bin/deploy-hetzner'", workflow)
        self.assertIn("deferred=true", workflow)
        self.assertIn("steps.rollout.outputs.changed == 'true'", workflow)

        self.assertIn("github.ref == 'refs/heads/main'", workflow)
        self.assertIn('bash bin/verify-main-ci "$DEPLOY_SHA"', workflow)
        self.assertIn("environment: production", workflow)
        self.assertIn("StrictHostKeyChecking=yes", workflow)
        self.assertIn("steps.wss.outcome == 'failure'", workflow)
        self.assertIn("bin/rollback-hetzner", workflow)
        self.assertIn('DEPLOY_SHA: ${{ github.sha }}', workflow)
        self.assertIn("ghcr.io/0b-ivan/caw-server:sha-$DEPLOY_SHA", workflow)
        self.assertNotIn("StrictHostKeyChecking=no", workflow)
        self.assertNotIn("bin/smoke", workflow)


    def gate(self, runs, requested_sha=TEST_SHA, current_sha=TEST_SHA):
        """Run the real gate with a local fake of the GitHub API, never the network."""
        with tempfile.TemporaryDirectory() as directory:
            fake = Path(directory) / "gh"
            fake.write_text(
                "#!/usr/bin/env python3\n"
                "import os, sys\n"
                "if sys.argv[1] != 'api': sys.exit(2)\n"
                "if sys.argv[2].endswith('/commits/main'):\n"
                "    print(os.environ['CAW_TEST_MAIN_SHA'])\n"
                "elif '/actions/workflows/ci.yml/runs?' in sys.argv[2]:\n"
                "    print(os.environ['CAW_TEST_RUNS'])\n"
                "else: sys.exit(3)\n"
            )
            fake.chmod(0o755)
            env = os.environ.copy()
            env.update({
                "PATH": directory + os.pathsep + env["PATH"],
                "GITHUB_REPOSITORY": "0b-ivan/CAW",
                "CAW_CI_WAIT_ATTEMPTS": "1",
                "CAW_CI_WAIT_SECONDS": "0",
                "CAW_TEST_MAIN_SHA": current_sha,
                "CAW_TEST_RUNS": json.dumps({"workflow_runs": runs}),
            })
            return subprocess.run(
                ["bash", str(CI_GATE), requested_sha],
                cwd=ROOT, env=env, capture_output=True, text=True, check=False,
            )

    @staticmethod
    def workflow_run(**changes):
        run = {
            "name": "C++ build and Compose smoke",
            "head_sha": TEST_SHA,
            "head_branch": "main",
            "event": "push",
            "status": "completed",
            "conclusion": "success",
        }
        run.update(changes)
        return run

    def test_ci_gate_requires_the_exact_successful_main_push(self):
        result = self.gate([self.workflow_run()])
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("PASS: full main push CI", result.stdout)

        # A passing PR check does not authorize production.
        for changed in [
            {"event": "pull_request"},
            {"head_branch": "feature"},
            {"head_sha": "b" * 40},
            {"status": "in_progress", "conclusion": None},
        ]:
            result = self.gate([self.workflow_run(**changed)])
            self.assertNotEqual(result.returncode, 0, changed)
        result = self.gate([self.workflow_run(conclusion="failure")])
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("failed", result.stderr)

    def test_ci_gate_rejects_superseded_or_invalid_commit(self):
        stale = self.gate([self.workflow_run()], current_sha="b" * 40)
        self.assertNotEqual(stale.returncode, 0)
        self.assertIn("not the current main HEAD", stale.stderr)
        malformed = self.gate([self.workflow_run()], requested_sha="not-a-sha")
        self.assertNotEqual(malformed.returncode, 0)
        self.assertIn("Invalid deployment commit SHA", malformed.stderr)


if __name__ == "__main__":
    unittest.main()
