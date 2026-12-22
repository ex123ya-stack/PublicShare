from pathlib import Path
import tempfile
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from generate import Registry


class TestRegistry(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name) / "system.prl"
        self.other = self.root.with_name("other.prl")
        self.reg = Registry()

    def test_cycle(self):
        self.root.write_text('IMPORT("other.prl")')
        self.other.write_text('IMPORT("system.prl")')
        with self.assertRaisesRegex(ValueError, 'cycle'):
            self.reg.visit(self.root)

    def test_diamond(self):
        self.root.write_text('DEPENDS("other.prl") IMPORT("other.prl") IMPORT("./other.prl")')
        self.other.write_text('REG_CONST(A,int,2) REG_PARAM(B,int,0,1)')
        self.reg.visit(self.root)
        self.assertEqual(list(self.reg.groups['PARAM']), ['B'])
        self.assertEqual(list(self.reg.groups['CONST']), ['A'])

    def test_literals(self):
        self.root.write_text('REG_PARAM(X,T,0,{.str="a,)//", /* } */ .x=F(1,2)})')
        self.reg.visit(self.root)
        self.assertIn('F(1,2)', self.reg.groups['PARAM']['X'][1][3])

    def test_invalid(self):
        for text in ['REG_PARAM(A,int,0,1)' * 2, 'REG_PARAM(X,T,0,{1,2)',
                     'REG_PARAM(X,int,0)', 'INVALID()', '/*']:
            self.root.write_text(text)
            with self.assertRaisesRegex(ValueError, 'system.prl:1'):
                Registry().visit(self.root)


if __name__ == '__main__':
    unittest.main()
