#!/usr/bin/env python3
"""autoplay.py - drive the game with a simple random player, for testing.

Usage: python3 tools/autoplay.py <command...>
  e.g. python3 tools/autoplay.py build/trail-host
       python3 tools/autoplay.py sim65 build/trail.sim
Set TRAIL_SEED to pick the game's seed and AUTOPLAY_SEED for the player.
Prints the full transcript, then checks no output line exceeds 40 columns.
"""
import os
import random
import subprocess
import sys

cmd = sys.argv[1:]
rng = random.Random(int(os.environ.get("AUTOPLAY_SEED", "1")))
p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE)
out = b""
store_plan = ["1", "3", "2", "300", "3", "5", "4", "3", "5", "2", "6"]
games = 0


def reply(s):
    p.stdin.write((s + "\n").encode())
    p.stdin.flush()


while True:
    ch = p.stdout.read(1)
    if not ch:
        break
    out += ch
    tail = out[-80:].decode(errors="replace")
    if tail.endswith("CHOICE? "):
        ctx = out[-400:].decode(errors="replace")
        if "WHO ARE YOU" in ctx:
            reply(str(rng.randint(1, 3)))
        elif "WHEN WILL YOU LEAVE" in ctx:
            reply(str(rng.randint(1, 5)))
        elif "6 LEAVE THE STORE" in ctx:
            reply(store_plan.pop(0) if store_plan else "6")
        elif "4 WAIT A DAY" in ctx:
            reply(str(rng.choice([1, 2, 3, 4])))
        elif "BARLOW" in ctx:
            reply(str(rng.randint(1, 2)))
        elif "GRUELING" in ctx or "BARE BONES" in ctx:
            reply(str(rng.randint(1, 3)))
        else:
            if os.environ.get("STRATEGY") == "travel":
                reply("1")
            else:
                reply(str(rng.choice([1, 1, 1, 1, 1, 1, 2, 3, 4, 5, 6])))
    elif tail.endswith("HOW MANY YOKES? ") or tail.endswith("HOW MANY POUNDS? ") or tail.endswith("HOW MANY? "):
        reply(store_plan.pop(0) if store_plan else "1")
    elif tail.endswith("(Y/N)? "):
        if "PLAY AGAIN" in tail:
            games += 1
            store_plan = ["1", "3", "2", "300", "3", "5", "4", "3", "5", "2", "6"]
            reply("Y" if games < 3 else "N")
        else:
            reply(rng.choice(["Y", "N"]))
    elif tail.endswith("RETURN "):
        reply("")
    elif tail.endswith("? "):
        reply(rng.choice(["", "ADA", "BEN"]))

p.wait()
text = out.decode(errors="replace")
print(text)
long_lines = [l for l in text.split("\n") if len(l) > 40]
print("LONG LINES:", long_lines)
