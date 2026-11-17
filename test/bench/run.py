import math
import os
import shlex
import signal
import sys
import threading
import time
from dataclasses import dataclass, field

base: str = os.path.dirname(os.path.abspath(__file__))
reps: int = int(os.environ.get("BENCH_REPS", "5"))
timeout_s: float = float(os.environ.get("BENCH_TIMEOUT", "300"))
time_wrapper: str = "/usr/bin/time"
rss_marker: str = "MXBENCHRSS"


@dataclass
class Impl:
    name: str
    argv: list[str]
    env: dict[str, str]


@dataclass
class Sample:
    seconds: float
    rss_kb: int


@dataclass
class Failure:
    reason: str


type Outcome = Sample | Failure


@dataclass
class Row:
    outcomes: list[Outcome] = field(default_factory=list)

    def samples(self) -> list[Sample]:
        return [o for o in self.outcomes if isinstance(o, Sample)]

    def best(self) -> float | None:
        got: list[Sample] = self.samples()
        if len(got) == len(self.outcomes) and got:
            return min(s.seconds for s in got)
        else:
            return None


def parse_impl(spec: str) -> Impl:
    name, _, command = spec.partition("=")
    words: list[str] = shlex.split(command)
    env: dict[str, str] = dict(os.environ)
    at: int = 0
    while at < len(words) and "=" in words[at] and "/" not in words[at].split("=")[0]:
        key, _, value = words[at].partition("=")
        env[key] = value
        at += 1
    argv: list[str] = words[at:]
    if os.path.sep in argv[0]:
        argv[0] = os.path.abspath(argv[0])
    return Impl(name, argv, env)


def run_once(impl: Impl, script: str) -> Outcome:
    devnull: int = os.open(os.devnull, os.O_RDWR)
    report_r, report_w = os.pipe()
    try:
        child: int = os.posix_spawnp(
            time_wrapper,
            [time_wrapper, "-f", f"{rss_marker} %M", *impl.argv, script],
            impl.env,
            file_actions=[
                (os.POSIX_SPAWN_DUP2, devnull, 0),
                (os.POSIX_SPAWN_DUP2, devnull, 1),
                (os.POSIX_SPAWN_DUP2, report_w, 2),
            ],
            setpgroup=0,
        )
    finally:
        os.close(devnull)
        os.close(report_w)
    start: float = time.monotonic()
    killer = threading.Timer(timeout_s, os.killpg, (child, signal.SIGKILL))
    killer.start()
    chunks: list[bytes] = []
    data: bytes = os.read(report_r, 65536)
    while data:
        chunks.append(data)
        data = os.read(report_r, 65536)
    os.close(report_r)
    _, status, _ = os.wait4(child, 0)
    elapsed: float = time.monotonic() - start
    killer.cancel()
    code: int = os.waitstatus_to_exitcode(status)
    rss_kb: int = 0
    for line in b"".join(chunks).decode(errors="replace").splitlines():
        if line.startswith(rss_marker):
            rss_kb = int(line.split()[1])
    if elapsed >= timeout_s:
        return Failure("timeout")
    elif code != 0:
        return Failure(f"exit {code}")
    else:
        return Sample(elapsed, rss_kb)


def show(outcome: Outcome) -> str:
    match outcome:
        case Sample(seconds=s):
            return f"{s:.3f}"
        case Failure(reason=r):
            return f"FAIL({r})"


def main() -> None:
    impls: list[Impl] = []
    picks: list[str] = []
    argv: list[str] = sys.argv[1:]
    at: int = 0
    while at < len(argv):
        if argv[at] == "--impl":
            impls.append(parse_impl(argv[at + 1]))
            at += 2
        else:
            picks.append(argv[at].removesuffix(".lua"))
            at += 1
    if not impls:
        print("usage: run.py --impl NAME=COMMAND [--impl NAME=COMMAND ...] [BENCH ...]")
        sys.exit(2)
    names: list[str] = sorted(n.removesuffix(".lua") for n in os.listdir(base) if n.endswith(".lua"))
    if picks:
        names = [n for n in names if n in picks]

    print(f"reps {reps}, times in seconds, rss in MB (max over reps)")
    rows: dict[str, list[Row]] = {}
    for name in names:
        script: str = os.path.join(base, name + ".lua")
        row: list[Row] = [Row() for _ in impls]
        for _ in range(reps):
            for impl, r in zip(impls, row):
                r.outcomes.append(run_once(impl, script))
        rows[name] = row
        for impl, r in zip(impls, row):
            got: list[Sample] = r.samples()
            rss: str = "-"
            if got:
                rss = f"{max(s.rss_kb for s in got) / 1024:.1f}"
            best: float | None = r.best()
            best_text: str = "-"
            if best is not None:
                best_text = f"{best:.3f}"
            print(f"{name:<16} {impl.name:<14} {' '.join(show(o) for o in r.outcomes)}  best {best_text}  rss {rss}", flush=True)

    head: Impl = impls[0]
    print(f"geomean of best time relative to {head.name} (below 1 is faster than {head.name})")
    for i, impl in enumerate(impls[1:], start=1):
        ratios: list[float] = []
        for name in names:
            ours: float | None = rows[name][0].best()
            theirs: float | None = rows[name][i].best()
            if ours is not None and theirs is not None and ours > 0:
                ratios.append(theirs / ours)
        if ratios:
            mean: float = math.exp(sum(math.log(r) for r in ratios) / len(ratios))
            print(f"{impl.name:<14} {mean:.3f}x over {len(ratios)} benchmarks")
        else:
            print(f"{impl.name:<14} no comparable benchmarks")


if __name__ == "__main__":
    main()
