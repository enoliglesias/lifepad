"""Assembles the project page into build/site: web/, the design guide as guide.html and, when the firmware has been
built, its images for the page's install button.

Usage: python scripts/build_site.py [--version TEXT]

Preview it with `python -m http.server -d build/site` and open http://localhost:8000 (the install button needs
HTTPS or localhost)."""
import argparse
import json
import pathlib
import shutil

ROOT = pathlib.Path(__file__).resolve().parent.parent
SITE = ROOT / "build" / "site"
FIRMWARE = ROOT / "firmware" / "build"
# The parts the install button writes, with the names web/firmware/manifest.json gives them.
PARTS = {
    "bootloader.bin": FIRMWARE / "bootloader" / "bootloader.bin",
    "partition-table.bin": FIRMWARE / "partition_table" / "partition-table.bin",
    # So the app the button writes to ota_0 boots even on a board that was running ota_1.
    "ota_data_initial.bin": FIRMWARE / "ota_data_initial.bin",
    "lifepad.bin": FIRMWARE / "lifepad.bin",
}


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--version", default="main", help="the firmware version the install button shows")
    args = parser.parse_args()

    if SITE.exists():
        shutil.rmtree(SITE)
    shutil.copytree(ROOT / "web", SITE)
    shutil.copyfile(ROOT / "design" / "mockups.html", SITE / "guide.html")

    manifest_path = SITE / "firmware" / "manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    manifest["version"] = args.version
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")

    missing = [name for name, src in PARTS.items() if not src.is_file()]
    if missing:
        print(f"No firmware build: the install button will not work ({', '.join(missing)} missing)")
    else:
        for name, src in PARTS.items():
            shutil.copyfile(src, SITE / "firmware" / name)
        print("Firmware copied for the install button")
    print(f"Site in {SITE.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
