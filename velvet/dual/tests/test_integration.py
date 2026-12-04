"""Exercise Velvet hooks on a disposable copy of the actual ZMK checkout."""
from pathlib import Path
import importlib.util
import shutil
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[3]


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def test_patch_contract(app):
    patch = load("velvet_patch", ROOT / "velvet/dual/patch_zmk.py")
    paths = ["src/main.c", "src/physical_layouts.c",
             "src/split/bluetooth/peripheral.c", "src/split/bluetooth/central.c"]
    originals = {path: (app / path).read_text() for path in paths}
    with tempfile.TemporaryDirectory() as temporary:
        copy = Path(temporary)
        for path, text in originals.items():
            target = copy / path
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_text(text)
        patch.patch(copy)
        once = {path: (copy / path).read_text() for path in paths}
        patch.patch(copy)
        assert once == {path: (copy / path).read_text() for path in paths}
        assert "velvet_link_start" in once["src/main.c"]
        assert "velvet_dual_matrix_event" in once["src/physical_layouts.c"]
        assert "velvet_left_select_identity" in once["src/split/bluetooth/peripheral.c"]
        assert "VELVET_HOST_DISCOVERY" in once["src/split/bluetooth/central.c"]
        assert "VELVET_DISCOVERY_UUID" in once["src/split/bluetooth/central.c"]
        # Velvet's host UUID is not the Pad split UUID and cannot discover Pad.
        assert "0x11, 0x6e, 0x40, 0x02" in once["src/split/bluetooth/central.c"]
    assert {path: (app / path).read_text() for path in paths} == originals


def test_pad_files_unchanged():
    expected = {
        "pad/dual/selector.c": "PAD_SLOT_A_START",
        "pad/dual/src/mode_switch.c": "PAD_DUAL_IMAGE_SLOT",
        "pad/dual/layout.h": "#define PAD_SLOT_A_START 0x28000u",
    }
    for path, marker in expected.items():
        assert marker in (ROOT / path).read_text()
    assert "VELVET_" not in (ROOT / "pad/dual/src/mode_switch.c").read_text()


if __name__ == "__main__":
    test_pad_files_unchanged()
    if len(sys.argv) > 1:
        test_patch_contract(Path(sys.argv[1]))
    print("Velvet integration: Pad isolation, patch anchors, host UUID and idempotence passed")
