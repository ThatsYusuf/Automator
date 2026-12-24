import sys, tempfile, unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "studio"))
from macro_format import Event, load, save, validate
class MacroTests(unittest.TestCase):
    def test_roundtrip(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"test.automacro"
            events=[Event(0,"M",-10,50), Event(500,"D",1),Event(20,"U",1)]
            save(p,events)
            self.assertEqual(load(p), events)
            self.assertEqual(p.read_text(),"AUTOMATOR 2\n0 M -10 50\n500 D 1 0\n20 U 1 0\n")
    def test_bad_events(self):
        for e in [Event(-1,"M",0),Event(0,"K",121),Event(0,"D",4),Event(0,"X",1),Event(0,"R",65,5)]:
            with self.subTest(e=e), self.assertRaises(ValueError): validate([e])
    def test_duration(self):
        with self.assertRaises(ValueError): validate([Event(3600000000,"M",1,2)]*25)
    def test_bad_file(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"bad.automacro"
            p.write_text("AUTOMATOR 2\n0 D 9 0\n")
            with self.assertRaises(ValueError): load(p)
    def test_save_preserves_original_on_validation_error(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"original.automacro"
            save(p,[Event(0,"M",0,0)])
            original=p.read_bytes()
            with self.assertRaises(ValueError): save(p,[Event(-1,"M",0,0)])
            self.assertEqual(p.read_bytes(),original)
if __name__=="__main__": unittest.main()
