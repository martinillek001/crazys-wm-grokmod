"""Offline recovery tests. Use a generated pixel grid, never an asset substitute."""
import io
from pathlib import Path
import tempfile
import unittest
import zipfile

from PIL import Image
import references as ref


class ReferenceTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        sheet = Image.frombytes("L", (4, 3), bytes(range(12)))
        self.pic = self.root/"grid.png"
        sheet.save(self.pic)
        self.raw = self.pic.read_bytes()
        self.member = "references/grid.png"
        self.digest = ref.sha(self.raw)

    def test_registered_originals(self):
        sheets = ref.sheets()
        self.assertEqual(len(sheets), 31)
        self.assertEqual(sheets["HOUSE-R"], ("references/HOUSE-R.png",
            "c83608ae870ffe79b6733425e033d7227e923192442504dcaaf68a3300210ec9"))

    def test_exact_crop(self):
        data = ref.read_sheet([self.pic], self.member, self.digest)
        crop = ref.panel(data, (1, 1, 3, 3))
        self.assertEqual(Image.open(io.BytesIO(crop)).tobytes(), bytes([5, 6, 9, 10]))
        with self.assertRaises(ValueError):
            ref.panel(data, (0, 0, 5, 1))

    def test_reject_substitute(self):
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            ref.read_sheet([self.pic], self.member, ref.sheets()["HOUSE-R"][1])

    def test_zip_and_parts(self):
        path = self.root/"fixture.zip"
        with zipfile.ZipFile(path, "w") as archive:
            archive.write(self.pic, "project/"+self.member)
        self.assertEqual(ref.read_sheet([path], self.member, self.digest), self.raw)
        parts = [self.root/"01", self.root/"02"]
        parts[0].write_bytes(path.read_bytes()[:64])
        parts[1].write_bytes(path.read_bytes()[64:])
        self.assertEqual(ref.read_sheet(parts, self.member, self.digest), self.raw)
        with zipfile.ZipFile(path, "a") as archive:
            archive.write(self.pic, self.member)
        with self.assertRaises(ValueError):
            ref.read_sheet([path], self.member, self.digest)

    def test_no_overwrite(self):
        ref.store(self.pic, self.raw)
        with self.assertRaises(FileExistsError):
            ref.store(self.pic, b"changed")


if __name__ == "__main__":
    unittest.main()
