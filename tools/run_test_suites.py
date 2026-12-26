#!/usr/bin/env python3

# Copyright (C) 2026 dudleylane
#
# This file is new in the dudleylane fork of QuantLib and is licensed
# under the GNU Affero General Public License v3.0 or later (AGPL-3.0+).
# See the LICENSE file in the repository root for the full license text.
#
# Unlike upstream QuantLib files (which remain under BSD-3-Clause — see
# LICENSE.TXT), this file and any derivative works of it are subject to
# the copyleft and network-use clauses of AGPL-3.0.
#
# This program is distributed in the hope that it will be useful, but WITHOUT
# ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
# FOR A PARTICULAR PURPOSE.  See the license for more details.

"""Run the test suite with each top-level suite in a process of its own, several at a time.

Usage: run_test_suites.py --jobs N --out <directory> -- <test binary> [<arguments>]

As one process, quantlib-test-suite uses one CPU, but for OpenMP's loops, and CI's longest jobs
waited on it longer than on anything else.  AddressSanitizer's process also grows over its suites,
to several GiB, so a few processes with a share of the suites each took more memory than CI's
machine can spare (#714).
This starts a process for every top-level suite the binary lists (--list_content), N at a time;
each ends with its suite and gives its memory back.  The suites in LONG start first, so that none
of them is left to run by itself at the end, and the others follow in the binary's order.

Each process gets --run_test=QuantLibTests/<suite>, writes its JUnit log to <directory>/<suite>.xml
and its output to <directory>/<suite>.txt, and takes the environment, the sanitizers' options
included, and the other arguments as they are given here.  When a process ends, this prints its
output under its exit status, its seconds and the most memory it took, folded into a group of the
step's log unless something is wrong.  Once a minute it names the suites that are running, so the
log of a job that runs out of time says where it was.

It exits 1 if a process exits other than 0 or leaves no JUnit log, once all the others have run,
and 2 on wrong arguments, a directory that exists already, or a list of suites that it can't use:
an empty one, or one with a suite that is disabled by default, which naming it would enable.  On
SIGINT or SIGTERM, with which a runner stops a cancelled step, it kills the running processes,
prints what they wrote, and exits 130 or 143.

A suite that runs like this doesn't see what the suites before it left behind in the process.  The
jobs that run the whole suite as one process check that.  Give tools/check_no_skipped_tests.py all
the JUnit logs: it fails unless each case ran in exactly one of them.
"""

import os
import re
import signal
import subprocess
import sys
import time

ROOT = "QuantLibTests"
HEARTBEAT = 60.0
GIB = 1024.0 * 1024.0  # in KiB, the unit of ru_maxrss

# The suites that take longest in asan's build, over a minute each.  A wrong or missing name costs
# time alone.
LONG = (
    "MarketModelTests",
    "BasketOptionTests",
    "CdoTests",
    "RiskFreeClockTests",
    "HestonSLVModelTests",
    "MarkovFunctionalTests",
    "HybridHestonHullWhiteProcessTests",
    "AsianOptionTests",
    "MarketModelCmsTests",
    "AndreasenHugeVolatilityInterplTests",
    "BarrierOptionTests",
    "HestonModelTests",
)

USAGE = "usage: run_test_suites.py --jobs N --out <directory> -- <test binary> [<arguments>]"


class Stopped(Exception):
    """SIGINT or SIGTERM arrived."""


def stop(signum, frame):
    raise Stopped(signum)


def list_suites(binary):
    """The binary's top-level suites in its order, or None with the reason printed."""
    listing = subprocess.run([binary, "--list_content"], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, text=True, errors="replace", check=False)
    suites, disabled = [], []
    below_root = False
    for line in listing.stdout.splitlines():
        if re.fullmatch(ROOT + r"\*?", line.rstrip()):
            below_root = True
        elif below_root:
            m = re.fullmatch(r" {4}(\w+)(\*?)", line.rstrip())
            if m:
                suites.append(m.group(1))
                if not m.group(2):
                    disabled.append(m.group(1))
    if listing.returncode != 0 or not suites or len(set(suites)) != len(suites):
        print(f"::error::{binary} --list_content exited {listing.returncode} and listed {len(suites)} suites, "
              f"{len(set(suites))} different ones, under {ROOT}; its output ends:")
        print("\n".join(listing.stdout.splitlines()[-20:]))
        return None
    if disabled:
        print(f"::error::suites disabled by default, which naming them would run: {', '.join(disabled)}")
        return None
    return suites


class Suite:
    """A top-level suite in a process of its own."""

    def __init__(self, name, out, command):
        self.name = name
        self.junit = os.path.join(out, name + ".xml")
        self.text = os.path.join(out, name + ".txt")
        self.start = time.monotonic()
        self.seconds = self.cpu = self.memory = 0.0
        self.code = None
        arguments = [command[0], f"--run_test={ROOT}/{name}", f"--logger=JUNIT,error,{self.junit}:HRF,message"]
        with open(self.text, "wb") as log:
            self.process = subprocess.Popen(arguments + command[1:], stdin=subprocess.DEVNULL, stdout=log,
                                            stderr=subprocess.STDOUT)

    def ended(self, options=os.WNOHANG):
        """Whether the process has ended; if so, its status, time and memory are known."""
        pid, status, usage = os.wait4(self.process.pid, options)
        if pid == 0:
            return False
        self.seconds = time.monotonic() - self.start
        self.cpu = usage.ru_utime + usage.ru_stime
        self.memory = usage.ru_maxrss / GIB
        self.code = self.process.returncode = os.waitstatus_to_exitcode(status)
        return True

    def report(self):
        """Print the process's output, folded into a group if all is well; return whether it is."""
        how = f"killed by signal {-self.code}" if self.code < 0 else f"exit {self.code}"
        fault = how if self.code != 0 else "" if os.path.isfile(self.junit) else "it wrote no JUnit log"
        print(("" if fault else "::group::") + f"{self.name}: {how} after {self.seconds:.0f} s, {self.memory:.2f} GiB")
        with open(self.text, encoding="utf-8", errors="replace") as log:
            sys.stdout.write(log.read())
        print(f"::error::{self.name}: {fault}; its output is above" if fault else "::endgroup::", flush=True)
        return not fault


def run(jobs, out, command):
    if os.path.exists(out):
        print(f"::error::{out} exists already")
        return 2
    suites = list_suites(command[0])
    if suites is None:
        return 2
    os.makedirs(out)
    first = [name for name in LONG if name in suites]
    waiting = first + [name for name in suites if name not in first]
    print(f"{len(suites)} suites, a process each, {jobs} at a time", flush=True)

    begin = beat = time.monotonic()
    running, done, failed = [], [], []
    signal.signal(signal.SIGINT, stop)
    signal.signal(signal.SIGTERM, stop)
    try:
        while waiting or running:
            while waiting and len(running) < jobs:
                running.append(Suite(waiting.pop(0), out, command))
            time.sleep(0.2)
            for suite in [suite for suite in running if suite.ended()]:
                running.remove(suite)
                done.append(suite)
                if not suite.report():
                    failed.append(suite.name)
            if time.monotonic() - beat >= HEARTBEAT:
                beat = time.monotonic()
                print(f"{len(done)} suites done; running: "
                      + ", ".join(f"{suite.name} ({beat - suite.start:.0f} s)" for suite in running), flush=True)
    except Stopped as e:
        signal.signal(signal.SIGINT, signal.SIG_IGN)
        signal.signal(signal.SIGTERM, signal.SIG_IGN)
        print(f"::error::stopped by signal {e.args[0]}; {len(done)} suites done, {len(waiting)} not started, running: "
              + ", ".join(suite.name for suite in running), flush=True)
        for suite in running:
            if suite.code is None:
                suite.process.kill()
                suite.ended(0)
            suite.report()
        return 128 + e.args[0]

    print(f"{len(done)} suites in {time.monotonic() - begin:.0f} s, "
          f"{sum(suite.cpu for suite in done):.0f} s of CPU time")
    print("longest: " + ", ".join(f"{suite.name} {suite.seconds:.0f} s"
                                  for suite in sorted(done, key=lambda suite: -suite.seconds)[:12]))
    largest = sorted(done, key=lambda suite: -suite.memory)
    print("most memory: " + ", ".join(f"{suite.name} {suite.memory:.2f} GiB" for suite in largest[:12])
          + f"; the {jobs} largest together {sum(suite.memory for suite in largest[:jobs]):.2f} GiB")
    if failed:
        print(f"::error::{len(failed)} of {len(done)} suites failed: {', '.join(failed)}")
        return 1
    return 0


def main(argv):
    args = argv[1:]
    if "--" not in args:
        print(USAGE, file=sys.stderr)
        return 2
    options, command = args[:args.index("--")], args[args.index("--") + 1:]
    values = dict(zip(options[::2], options[1::2]))
    if len(options) != 4 or set(values) != {"--jobs", "--out"} or not values["--jobs"].isdigit() \
            or int(values["--jobs"]) < 1 or not command:
        print(USAGE, file=sys.stderr)
        return 2
    return run(int(values["--jobs"]), values["--out"], command)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
