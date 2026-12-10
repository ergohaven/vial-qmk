#!/usr/bin/env python3
"""Publish committed main after local UID and workflow-contract checks.

Run with the authorized GH_TOKEN and repository Git identity configured:
    python3 util/publish_ergohaven.py

Checks exercise the exact committed source before a normal fast-forward push.
GitHub Actions is not a publication dependency. Protection settings, tags,
release workflows and the historical ci/source-check ref are never changed.
"""

import argparse
import datetime
import fcntl
import json
import os
from pathlib import Path
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
REPO = "ergohaven/vial-qmk"
REMOTE = "https://github.com/" + REPO + ".git"
PRODUCTION = "main"
ACTOR = "kissetfall"
EMAIL = "j@ergohaven.xyz"
LOCAL_CHECKS = (
    ("Check Vial UIDs", ("util/ci_vial_verify_uid.py",)),
    ("Workflow and policy contracts", ("-m", "unittest", "discover", "-s", ".github/scripts", "-p", "test_*.py", "-v")),
)


class PublishError(RuntimeError):
    pass


def require(condition, message):
    if not condition:
        raise PublishError(message)


def protection_checks(protection, rules):
    """Validate the approved local-check route, never change remote policy."""
    require(not rules, "Additional branch rules require a publication-policy review")
    require(not protection.get("required_pull_request_reviews"), "Production requires a PR")
    require(not protection.get("restrictions"), "Production has restricted push actors")
    for key in ("lock_branch", "required_signatures", "allow_force_pushes", "allow_deletions"):
        require(not protection.get(key, {}).get("enabled"), "Unsupported protection setting: " + key)
    require(not protection.get("required_status_checks"),
            "Production still requires remote status checks; do not bypass them")


class Publisher:
    def __init__(self, receipt):
        self.receipt = receipt

    def command(self, args, *, optional=False):
        result = subprocess.run(args, cwd=ROOT, capture_output=True, text=True, timeout=180,
                                env={**os.environ, "GIT_TERMINAL_PROMPT": "0"})
        if result.returncode and not optional:
            raise PublishError("Command failed: " + " ".join(args[:3]) + "\n" + result.stderr)
        return result

    def git(self, *args):
        return self.command(["git", *args]).stdout.strip()

    def api(self, path, *args):
        result = self.command(["gh", "api", "--hostname", "github.com", path, *args])
        payload = json.loads(result.stdout)
        require(not isinstance(payload, dict) or not payload.get("errors"), "GitHub API returned errors")
        return payload

    def save(self, name, value):
        text = json.dumps(value, indent=2) + "\n"
        token = os.environ.get("GH_TOKEN", "")
        if token:
            text = text.replace(token, "[REDACTED]")
        (self.receipt / name).write_text(text)

    def identity(self):
        require(bool(os.environ.get("GH_TOKEN")), "Load the authorized credential as GH_TOKEN first")
        require(self.api("user")["login"] == ACTOR, "Unexpected GitHub writer")
        require(self.git("config", "user.name") == ACTOR, "Unexpected repository Git author")
        require(self.git("config", "user.email") == EMAIL, "Unexpected repository Git email")
        for role in ("AUTHOR", "COMMITTER"):
            require(self.git("var", "GIT_" + role + "_IDENT").startswith(ACTOR + " <" + EMAIL + "> "),
                    "Unexpected effective Git " + role.lower())
        for kind in ((), ("--push",)):
            require(self.git("remote", "get-url", *kind, "origin") == REMOTE, "Unexpected origin URL")

    def branch(self, name):
        refs = self.api("repos/" + REPO + "/git/matching-refs/heads/" + name)
        matches = [r for r in refs if r["ref"] == "refs/heads/" + name]
        require(len(matches) <= 1, "Ambiguous branch response")
        return matches[0]["object"]["sha"] if matches else None

    def policy(self):
        path = "repos/" + REPO + "/branches/" + PRODUCTION
        branch = self.api(path)
        require(branch["protected"] is True, "Production protection must remain enabled")
        protection = self.api(path + "/protection")
        rules = self.api("repos/" + REPO + "/rules/branches/" + PRODUCTION)
        protection_checks(protection, rules)
        return branch["commit"]["sha"], protection

    def ancestry(self, base, candidate):
        result = self.command(["git", "merge-base", "--is-ancestor", base, candidate], optional=True)
        require(result.returncode == 0, "Candidate must descend from the live destination; fetch and reconcile first")

    def source_unchanged(self, candidate, tree):
        require(self.git("branch", "--show-current") == "main", "Publish only from canonical main")
        require(self.git("rev-parse", "HEAD") == candidate
                and self.git("rev-parse", "HEAD^{tree}") == tree, "Candidate changed during local checks")
        require(not self.git("status", "--porcelain=v1", "--untracked-files=all"),
                "Commit only the accepted source inventory before publishing")

    def local_checks(self, candidate, tree, timeout):
        results = []
        env = {**os.environ, "PYTHONDONTWRITEBYTECODE": "1", "GIT_TERMINAL_PROMPT": "0"}
        # The checks need no remote credentials; keep their logs secret-free.
        for name in ("GH_TOKEN", "GITHUB_TOKEN", "GITHUB_TOKEN_DASH"):
            env.pop(name, None)
        for name, args in LOCAL_CHECKS:
            self.source_unchanged(candidate, tree)
            command = [sys.executable, *args]
            started = time.monotonic()
            try:
                result = subprocess.run(command, cwd=ROOT, env=env, capture_output=True,
                                        text=True, timeout=timeout)
                record = {"name": name, "command": command, "exit_code": result.returncode,
                          "stdout": result.stdout, "stderr": result.stderr, "timed_out": False}
            except subprocess.TimeoutExpired as error:
                def text(value):
                    return value.decode(errors="replace") if isinstance(value, bytes) else (value or "")
                record = {"name": name, "command": command, "exit_code": None,
                          "stdout": text(error.stdout), "stderr": text(error.stderr), "timed_out": True}
            record["seconds"] = time.monotonic() - started
            results.append(record)
            self.save("local-checks.json", {"candidate": candidate, "tree": tree, "checks": results})
            require(not record["timed_out"] and record["exit_code"] == 0,
                    "Local check failed: " + name + "; see " + str(self.receipt / "local-checks.json"))
            self.source_unchanged(candidate, tree)
            print("Local check passed: " + name, flush=True)
        return results

    def verify_remote_commit(self, sha, tree):
        commit = self.api("repos/" + REPO + "/git/commits/" + sha)
        require(commit["sha"] == sha and commit["tree"]["sha"] == tree, "Remote source tree mismatch")
        for role in ("author", "committer"):
            require(commit[role]["name"] == ACTOR and commit[role]["email"] == EMAIL,
                    "Remote publication commit has unexpected attribution")

    def push(self, candidate, ref):
        require(ref == PRODUCTION, "This publisher only writes production main")
        self.identity()
        result = self.command(["git", "-c", "credential.helper=", "-c",
                               "credential.helper=!gh auth git-credential", "-c", "push.followTags=false",
                               "push", "origin", candidate + ":refs/heads/" + ref], optional=True)
        self.save("push-main.json", {"candidate": candidate, "ref": ref, "returncode": result.returncode,
                                     "stdout": result.stdout, "stderr": result.stderr})
        # Read back even after a transport failure: the server might have accepted it.
        require(self.branch(ref) == candidate, "Destination readback mismatch; inspect the saved push result")
        require("bypassed" not in (result.stdout + result.stderr).lower(),
                "GitHub reported a protection bypass; destination changed, stop further writes")
        require(result.returncode == 0, "Push outcome needs reconciliation; do not repeat it blindly")

    def publish(self, timeout):
        self.identity()
        candidate = self.git("rev-parse", "HEAD")
        tree = self.git("rev-parse", "HEAD^{tree}")
        self.source_unchanged(candidate, tree)
        base, protection = self.policy()
        self.save("intent.json", {"candidate": candidate, "tree": tree, "base": base,
                                   "production": PRODUCTION, "validation": "local", "protection": protection})
        if base == candidate:
            self.verify_remote_commit(candidate, tree)
            self.save("published.json", {"sha": candidate, "tree": tree, "base": base,
                                         "already_published": True, "checks_executed": False})
            return candidate
        self.ancestry(base, candidate)
        incoming = self.git("log", "--format=%H%x09%an%x09%ae%x09%cn%x09%ce", base + ".." + candidate)
        for line in incoming.splitlines():
            require(line.split("\t")[1:] == [ACTOR, EMAIL, ACTOR, EMAIL],
                    "Incoming unpublished history has an unexpected author or committer")
        require(incoming, "No candidate commits")
        checks = self.local_checks(candidate, tree, timeout)
        self.identity()
        require(self.policy() == (base, protection), "Production moved or protection changed during local checks")
        self.source_unchanged(candidate, tree)
        self.push(candidate, PRODUCTION)
        self.verify_remote_commit(candidate, tree)
        after, after_protection = self.policy()
        require(after == candidate and after_protection == protection,
                "Production or its protection differs after publication")
        self.save("published.json", {"sha": candidate, "tree": tree, "base": base,
                                     "validation": "local", "checks": [check["name"] for check in checks],
                                     "protection_unchanged": True, "firmware_build_executed": False})
        return candidate


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--timeout", type=int, default=180, help="Maximum seconds for each local check")
    args = parser.parse_args()
    require(args.timeout > 0, "Timeout must be positive")
    git_dir = Path(subprocess.check_output(["git", "rev-parse", "--absolute-git-dir"], cwd=ROOT, text=True).strip())
    with (git_dir / "ergohaven-publish.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        receipt = git_dir / "ergohaven-publish" / datetime.datetime.now().strftime("%Y%m%d-%H%M%S-%f")
        receipt.mkdir(parents=True)
        publisher = Publisher(receipt)
        print("Publication receipt: " + str(receipt), flush=True)
        try:
            sha = publisher.publish(args.timeout)
        except (PublishError, OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
            message = str(error).replace(os.environ.get("GH_TOKEN") or "\0", "[REDACTED]")
            publisher.save("stopped.json", {"error": message})
            print("Publication stopped: " + message, file=sys.stderr)
            return 1
        print("Published: https://github.com/" + REPO + "/tree/" + sha, flush=True)
        return 0


if __name__ == "__main__":
    sys.exit(main())
