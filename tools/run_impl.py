#!/usr/bin/env python3
import os
import argparse
import ndjson
import time
import signal
from subprocess import Popen

"""
Runner for the C two-phase implementation.

Expected binaries in PATH:
  - server   (the message router)
  - client   (tm/rm client)

The runner starts:
  1) server on port 6869 (unordered by default, matching the Java runner)
  2) TM client
  3) RM clients
Then waits for completion and terminates everything.

Config file is NDJSON with two lines:
  {"RM":["rm-0","rm-1",...]}
  {"TM":["tm"]}
"""


def read_json(filename):
    with open(filename) as f:
        return ndjson.load(f)


def _terminate_gracefully(proc: Popen, sig=signal.SIGTERM):
    if not proc:
        return
    try:
        if proc.poll() is None:
            proc.send_signal(sig)
    except Exception:
        pass


def _kill_force(proc: Popen, sig=signal.SIGKILL):
    if not proc:
        return
    try:
        if proc.poll() is None:
            proc.send_signal(sig)
    except Exception:
        pass


def run(
    RMs,
    TM,
    port: int = 6869,
    unordered: bool = True,
    base_duration: int = 10,
    rm_step: int = 20,
    start_delay_s: float = 2.0,
):
    server_process = None
    tm_process = None
    rm_processes = []

    try:
        print("--- Run server ---")
        server_args = ["server", str(port)]
        if unordered:
            server_args.append("unordered")
        server_process = Popen(server_args)

        # Wait the server to run, otherwise some manager might start before the server
        time.sleep(start_delay_s)

        print("--- Run TM client ---")
        # Init duration long enough to let RMs send Prepared before TM starts receiving
        tm_duration = base_duration
        tm_args = ["client", "localhost", str(port), "tm", str(TM)]
        for rm in RMs:
            tm_args.append(str(rm))
        tm_args.append(str(tm_duration))
        tm_process = Popen(tm_args)

        print("--- Run RM clients ---")
        duration = base_duration
        for rm in RMs:
            rm_args = ["client", "localhost", str(port), "rm",
                       str(rm), str(TM), str(duration)]
            p = Popen(rm_args)
            rm_processes.append(p)
            duration += rm_step

        # Wait for all clients to finish
        tm_process.wait()
        for p in rm_processes:
            p.wait()

    finally:
        # Terminate all processes (best-effort)
        _terminate_gracefully(tm_process, signal.SIGTERM)
        for p in rm_processes:
            _terminate_gracefully(p, signal.SIGTERM)
        _terminate_gracefully(server_process, signal.SIGTERM)

        # Give them a moment to exit cleanly
        time.sleep(0.2)

        # Force kill if needed
        _kill_force(tm_process, signal.SIGKILL)
        for p in rm_processes:
            _kill_force(p, signal.SIGKILL)
        _kill_force(server_process, signal.SIGKILL)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(
        description="Run the C two-phase demo using an NDJSON config.")
    parser.add_argument(
        "--config", type=str, default="conf.ndjson", help="Config NDJSON file")
    parser.add_argument(
        "--port", type=int, default=6869, help="Server port")
    parser.add_argument(
        "--unordered", action="store_true", default=True,
        help="Use unordered message delivery (default: true)")
    parser.add_argument(
        "--fifo", action="store_true", help="Force FIFO message delivery")
    parser.add_argument(
        "--duration", type=int, default=10,
        help="Base duration (ms) for TM init and RM task")
    parser.add_argument(
        "--rm-step", type=int, default=20,
        help="Increment (ms) added to each next RM duration")
    parser.add_argument(
        "--start-delay", type=float, default=2.0,
        help="Delay (seconds) after server start")

    args = parser.parse_args()

    if args.fifo:
        args.unordered = False

    config = read_json(args.config)
    rms = config[0]["RM"]
    tm = config[1]["TM"][0]

    run(
        RMs=rms,
        TM=tm,
        port=args.port,
        unordered=args.unordered,
        base_duration=args.duration,
        rm_step=args.rm_step,
        start_delay_s=args.start_delay,
    )
