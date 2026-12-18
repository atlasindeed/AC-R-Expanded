"""Disc-free checks for the weapon-v1 companion reader."""
from io import StringIO
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools/headless"))
from weapon_report import summarize


class WeaponReport(unittest.TestCase):
    def setUp(self):
        self.matches = ("tier,stage,opponent,seed,swap,ap_player,ap_foe,"
                        "ammo_start_player,ammo_end_player,ammo_start_foe,ammo_end_foe\n")
        self.log = ['{"schema":"acr-imported-arena/v1","stage":11,"seeds":1}\n']
        for tier in ("stock", "mid", "meta"):
            for mode in ("legacy", "modern"):
                for swap in (0, 1):
                    key = f"{tier},11,{mode},1,{swap}"
                    self.matches += f"{key},97,85,10,9,0,0\n"
                    self.log.extend([
                        f'weapon-v1,{key},0,0,"test,gun",100,10,9,1,0,1,10,5,0,1\n',
                        f'weapon-v1,{key},1,0,"blade",100,0,0,0,0,0,0,0,2,0\n'])

    def test_totals(self):
        stats = summarize(StringIO(self.matches), self.log)
        gun = stats["stock", "legacy", "player", "test,gun"]
        self.assertEqual((gun["ap"], gun["ammo"], gun["self_ap"]), (30, 2, 2))

    def test_corruption(self):
        for log in (self.log[:-1], self.log + self.log[-1:],
                    [s.replace(",10,5,0,1", ",10,6,0,1") for s in self.log],
                    [s.replace(",10,9,", ",10,8,") for s in self.log]):
            with self.assertRaises(ValueError):
                summarize(StringIO(self.matches), log)


if __name__ == "__main__":
    unittest.main()
