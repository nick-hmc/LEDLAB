# Geeft OTA_PASS uit include/secrets.h door aan espota (draadloos uploaden).
import os
import re
import sys

Import("env")  # noqa: F821  (komt van PlatformIO)

path = os.path.join(env.subst("$PROJECT_DIR"), "include", "secrets.h")  # noqa: F821
try:
    with open(path, encoding="utf-8") as f:
        match = re.search(r'^\s*#define\s+OTA_PASS\s+"([^"]*)"', f.read(), re.M)
except FileNotFoundError:
    sys.exit("include/secrets.h ontbreekt: kopieer include/secrets.example.h en vul hem in")

password = match.group(1) if match else ""
if not re.fullmatch(r"[A-Za-z0-9_-]{8,}", password):
    sys.exit("OTA_PASS in include/secrets.h: minimaal 8 tekens, alleen letters, cijfers, - en _")

env.Append(UPLOADERFLAGS=["--auth=" + password])  # noqa: F821
