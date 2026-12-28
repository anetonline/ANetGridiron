#!/usr/bin/env python3
"""The help pages fit their frame, and every source file is plain ASCII."""
import glob, os, re, sys
top = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
src = open(top + "/src/office.c").read()
i = src.index("*const P[5][16]"); bad = [s for s in re.findall(r'"([^"]*)"', src[i:src.index("int p = 0, i, k;", i)]) if len(s) > 75]
bad += [f for f in glob.glob(top + "/src/*.[ch]") if not open(f, "rb").read().isascii()]
sys.exit("FAILED: %s" % bad if bad else print("all good"))
