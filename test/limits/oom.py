import os
import resource
import subprocess
import sys

base: str = os.path.dirname(os.path.abspath(__file__))
root: str = os.path.abspath(os.path.join(base, "..", ".."))
minivm: str = os.path.join(root, "build", "bin", "minivm")
host: str = os.path.join(root, "build", "embed", "host")
limit_bytes: int = 700 * 1024 * 1024
timeout_s: float = float(os.environ.get("OOM_TEST_TIMEOUT", "300"))
probes: list[tuple[str, list[str], str]] = [
    ("oom.lua", [minivm, "oom.lua"], "false\tnot enough memory\nalive\t1000\n"),
    ("oom_grow.lua", [minivm, "oom_grow.lua"], "false\toom_grow.lua:6: not enough memory\nalive\t1000\n"),
    ("host oom", [host, "oom"], "ok\n"),
]


def limit_address_space() -> None:
    resource.setrlimit(resource.RLIMIT_AS, (limit_bytes, limit_bytes))


def main() -> None:
    failures: int = 0
    for name, argv, expected in probes:
        proc = subprocess.run(
            argv,
            cwd=base,
            capture_output=True,
            text=True,
            timeout=timeout_s,
            preexec_fn=limit_address_space,
        )
        if proc.stdout != expected or proc.returncode != 0:
            print(f"{name}: FAIL exit={proc.returncode} stdout={proc.stdout!r} stderr={proc.stderr!r}")
            failures += 1
        else:
            print(f"{name}: ok")
    if failures != 0:
        sys.exit(1)


if __name__ == "__main__":
    main()
