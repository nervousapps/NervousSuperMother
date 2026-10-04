#!/usr/bin/env python3
import subprocess, sys

result = subprocess.run(
    [sys.executable, '-c', '''
import subprocess, sys
p = subprocess.run(["pio", "run"], capture_output=True, text=True, timeout=600, cwd="/Users/achillepenet/Documents/Arduino/NervousSuperMother")
combined = p.stdout + p.stderr
lines = combined.split("\\n")
for line in lines:
    ll = line.lower()
    if "error" in ll or "linking" in ll or "failed" in ll or "took" in ll or "warning:" in ll:
        print(line)
print("---")
print("\\n".join(lines[-10:]))
print("Exit:", p.returncode)
'''],
    capture_output=True, text=True, timeout=600
)
print(result.stdout)
if result.stderr:
    print("STDERR:", result.stderr[:500])
