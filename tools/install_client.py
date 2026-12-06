#!/usr/bin/env python3
"""Classless client install, with this fork's quality versions included.

mod-dungeon-master (classless fork) gives Heroes blue and epic (and green)
versions of the classless gear (data/sql/db-world/dm_classless_quality_versions.sql).
The 3.3.5 client draws an item's icon from its own Item.dbc, and only the
classless client installer writes that file: it registers the items listed in
its items_manifest.json. Our versions are not in that list, so they show a "?".

This runs the classless installer unchanged, from a temporary copy whose
items_manifest.json also lists our versions (same model, type and material as
the piece they were copied from). Nothing in mod-classless-wildcard is edited.

Use it INSTEAD of mod-classless-wildcard's install.sh, every time you would
run that (first install, and after every classless update). WoW must be closed.

    python3 tools/install_client.py "/path/to/WoW"
    python3 tools/install_client.py "/path/to/WoW" --uninstall

Any option is passed on to the classless installer. Needs Python 3.7+.
"""

import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
MODULES = os.path.dirname(os.path.dirname(HERE))
CLASSLESS = os.path.join(MODULES, "mod-classless-wildcard")
CLIENT_PATCH = os.path.join(CLASSLESS, "client-patch")
CLIENT_ADDON = os.path.join(CLASSLESS, "client-addon")
HEIRLOOM_SQL = os.path.join(CLASSLESS, "data", "sql", "db-world", "cw_items_heirlooms.sql")

# Must match dm_classless_quality_versions.sql and ClasslessRewards.cpp.
RANGE_MIN, RANGE_MAX = 990200, 990999
VERSION_STEP = 10000          # version entry = original + STEP * (quality - 1)
QUALITIES = (2, 3, 4)         # green, blue, epic


def heirloom_entries():
    """Heirlooms get no versions; their entries, from the classless SQL."""
    if not os.path.isfile(HEIRLOOM_SQL):
        return set()
    with open(HEIRLOOM_SQL, encoding="utf-8") as handle:
        return {int(m) for m in re.findall(r"^\s*\((\d{6,7})\s*,", handle.read(), re.M)}


def find_python():
    """The Python install.sh would use: its private client-patch/.venv when it
    made one (because pip refused to install Pillow for the system Python),
    otherwise this one. The installer needs Pillow to paint icons."""
    venv = os.path.join(CLIENT_PATCH, ".venv", "bin", "python")
    for candidate in (venv, sys.executable):
        if os.path.isfile(candidate) and subprocess.call(
                [candidate, "-c", "import PIL"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL) == 0:
            return candidate
    sys.exit("The Python library Pillow is missing. Run mod-classless-wildcard's "
             "client-patch/install.sh once (it installs Pillow), then run this again.")


def main(argv):
    if not os.path.isfile(os.path.join(CLIENT_PATCH, "install.py")):
        sys.exit("mod-classless-wildcard not found next to this module (looked in %s)" % CLASSLESS)
    python = find_python()

    with open(os.path.join(CLIENT_PATCH, "items_manifest.json"), encoding="utf-8") as handle:
        manifest = json.load(handle)
    items = manifest.get("items", [])
    known = {it["entry"] for it in items}
    heirlooms = heirloom_entries()

    # Every classless weapon and armour piece, in every quality slot. The slot
    # of the piece's own quality has no item on the server; its Item.dbc row
    # is simply never asked for.
    added = []
    for it in list(items):
        entry = it.get("entry", 0)
        if not (RANGE_MIN <= entry <= RANGE_MAX) or it.get("cls") not in (2, 4) or entry in heirlooms:
            continue
        for quality in QUALITIES:
            version = dict(it)
            version["entry"] = entry + VERSION_STEP * (quality - 1)
            if version["entry"] not in known:
                known.add(version["entry"])
                added.append(version)

    manifest["items"] = items + added
    manifest["count"] = len(manifest["items"])

    work = tempfile.mkdtemp(prefix="dm-classless-client-")
    code = 1
    try:
        # the installer finds its addon at ../client-addon, so keep the layout
        patch_copy = os.path.join(work, "client-patch")
        shutil.copytree(CLIENT_PATCH, patch_copy, ignore=shutil.ignore_patterns("__pycache__", ".venv"))
        if os.path.isdir(CLIENT_ADDON):
            shutil.copytree(CLIENT_ADDON, os.path.join(work, "client-addon"))
        with open(os.path.join(patch_copy, "items_manifest.json"), "w", encoding="utf-8") as handle:
            json.dump(manifest, handle, indent=1, sort_keys=True)

        print("Dungeon Master (classless fork): %d quality versions added to the %d classless items"
              % (len(added), len(items)))
        print("Running the classless installer...\n")
        code = subprocess.call([python, os.path.join(patch_copy, "install.py")] + argv)

        # keep the remembered WoW folder for the next run of either installer
        remembered = os.path.join(patch_copy, "install_path.txt")
        if os.path.isfile(remembered):
            shutil.copyfile(remembered, os.path.join(CLIENT_PATCH, "install_path.txt"))
    finally:
        shutil.rmtree(work, ignore_errors=True)
    return code


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
